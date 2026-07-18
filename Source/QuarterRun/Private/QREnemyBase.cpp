#include "QREnemyBase.h"

#include "QREnergyShard.h"
#include "QRGameInstance.h"
#include "QRHealthComponent.h"
#include "QRPlayerPawn.h"
#include "QRWaveDirector.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"

AQREnemyBase::AQREnemyBase()
{
	PrimaryActorTick.bCanEverTick = true;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(50.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_Pawn);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetGenerateOverlapEvents(true);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HealthComponent = CreateDefaultSubobject<UQRHealthComponent>(TEXT("Health"));
	EnergyShardClass = AQREnergyShard::StaticClass();

	Tags.Add(TEXT("Enemy"));
	Tags.Add(TEXT("Team.Enemy"));
}

void AQREnemyBase::BeginPlay()
{
	Super::BeginPlay();
	ResolveVisualMesh();

	HealthComponent->Initialize(MaxHealth);
	LastObservedHealth = HealthComponent->GetHealth();
	HealthComponent->OnHealthChanged.AddUObject(this, &AQREnemyBase::HandleHealthChanged);
	HealthComponent->OnDeath.AddUObject(this, &AQREnemyBase::HandleDeath);

	DynamicMaterial = Mesh->CreateAndSetMaterialInstanceDynamic(0);
	if (DynamicMaterial)
	{
		DefaultEmissiveStrength = DynamicMaterial->K2_GetScalarParameterValue(TEXT("EmissiveStrength"));
		PresentationEmissiveStrength = DefaultEmissiveStrength;
	}
	AcquireTargetPlayer();
	FindAndRegisterWaveDirector();

	SetEnemyState(EQREnemyState::Spawn);
	GetWorldTimerManager().SetTimer(
		StateTimer,
		this,
		&AQREnemyBase::OnSpawnFinished,
		FMath::Max(SpawnTime, UE_SMALL_NUMBER),
		false);
}

void AQREnemyBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this);
	HealthComponent->OnHealthChanged.RemoveAll(this);
	HealthComponent->OnDeath.RemoveAll(this);

	if (AQRWaveDirector* Director = WaveDirector.Get())
	{
		Director->UnregisterEnemy(this);
	}
	WaveDirector.Reset();
	TargetPlayer.Reset();
	Super::EndPlay(EndPlayReason);
}

void AQREnemyBase::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsDead())
	{
		return;
	}

	if (!TargetPlayer.IsValid())
	{
		TargetRefreshRemaining -= DeltaSeconds;
		if (TargetRefreshRemaining <= 0.0f)
		{
			AcquireTargetPlayer();
		}
	}
	EnforceArenaBounds();
}

bool AQREnemyBase::IsDead() const
{
	return State == EQREnemyState::Dead || !HealthComponent || HealthComponent->IsDead();
}

FQRDamageResult AQREnemyBase::ReceiveDirectionalDamage(
	const float Damage,
	const FVector SourceLocation,
	AActor* SourceActor,
	const EQRTeam SourceTeam)
{
	FQRDamageSpec Spec;
	Spec.Damage = Damage;
	Spec.bCanCrit = false;
	Spec.SourceActor = SourceActor;
	Spec.SourceTeam = SourceTeam;
	return HealthComponent->ApplyDamage(Spec);
}

void AQREnemyBase::InterruptAttackWindup()
{
	// Derived FSMs decide how interruption enters their recovery state.
}

void AQREnemyBase::SetWaveDirector(AQRWaveDirector* InDirector)
{
	if (WaveDirector.Get() == InDirector)
	{
		return;
	}

	if (AQRWaveDirector* PreviousDirector = WaveDirector.Get())
	{
		PreviousDirector->UnregisterEnemy(this);
	}
	WaveDirector = InDirector;
	if (IsValid(InDirector) && !IsDead())
	{
		GetWorldTimerManager().ClearTimer(DirectorRegistrationTimer);
		InDirector->RegisterEnemy(this);
	}
}

void AQREnemyBase::OnSpawnFinished()
{
	if (!IsDead())
	{
		SetEnemyState(EQREnemyState::Seek);
	}
}

void AQREnemyBase::HandleHealthChanged(const float CurrentHealth, const float InMaxHealth)
{
	if (CurrentHealth + UE_SMALL_NUMBER < LastObservedHealth)
	{
		FlashOnHit();
	}
	LastObservedHealth = CurrentHealth;
}

void AQREnemyBase::HandleDeath(AActor* DeadActor)
{
	if (bDeathHandled)
	{
		return;
	}

	bDeathHandled = true;
	GetWorldTimerManager().ClearAllTimersForObject(this);
	SetEnemyState(EQREnemyState::Dead);
	SetActorEnableCollision(false);
	SetActorTickEnabled(false);
	DropEnergyShard();

	if (AQRWaveDirector* Director = WaveDirector.Get())
	{
		Director->UnregisterEnemy(this);
	}
	WaveDirector.Reset();

	if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
	{
		GameInstance->RecordKill();
	}
	OnEnemyDied.Broadcast(this, ExperienceValue);

	GetWorldTimerManager().SetTimer(
		DeathTimer,
		this,
		&AQREnemyBase::FinalizeDeath,
		0.12f,
		false);
}

void AQREnemyBase::SetEnemyState(const EQREnemyState NewState)
{
	if (State == NewState)
	{
		return;
	}
	const EQREnemyState PreviousState = State;
	State = NewState;
	OnEnemyStateChanged.Broadcast(this, PreviousState, State);
}

void AQREnemyBase::BeginTelegraph(const float Duration, const FVector& Direction)
{
	SetEnemyState(EQREnemyState::Telegraph);
	OnAttackTelegraph.Broadcast(this, FMath::Max(0.0f, Duration), Direction.GetSafeNormal2D());
}

void AQREnemyBase::MoveWithSteering(
	const FVector& DesiredDirection,
	const float DesiredSpeed,
	const float DeltaSeconds)
{
	if (IsDead() || DeltaSeconds <= 0.0f)
	{
		return;
	}

	FVector PlanarDesired = DesiredDirection;
	PlanarDesired.Z = 0.0f;
	FVector Velocity = PlanarDesired.GetSafeNormal() * FMath::Max(0.0f, DesiredSpeed);
	Velocity += ComputeSeparationVelocity();
	Velocity += ComputeBoundarySteering();
	Velocity.Z = 0.0f;
	Velocity = Velocity.GetClampedToMaxSize(FMath::Max(DesiredSpeed, MoveSpeed) + SeparationStrength);

	FHitResult Hit;
	AddActorWorldOffset(Velocity * DeltaSeconds, true, &Hit);
	EnforceArenaBounds();
}

void AQREnemyBase::FaceTarget(const float DeltaSeconds, const float TurnSpeed)
{
	const FVector Direction = GetPlanarDirectionToTarget();
	if (Direction.IsNearlyZero())
	{
		return;
	}
	const FRotator TargetRotation = Direction.Rotation();
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), TargetRotation, DeltaSeconds, TurnSpeed));
}

bool AQREnemyBase::ApplyDamageToTarget(const float Damage) const
{
	AQRPlayerPawn* Player = TargetPlayer.Get();
	if (!IsValid(Player) || Damage <= 0.0f)
	{
		return false;
	}
	const FQRDamageResult Result = Player->ReceivePlayerDamage(Damage, const_cast<AQREnemyBase*>(this));
	return Result.AppliedDamage > 0.0f;
}

float AQREnemyBase::GetTargetDistance2D() const
{
	const AQRPlayerPawn* Player = TargetPlayer.Get();
	return IsValid(Player) ? FVector::Dist2D(GetActorLocation(), Player->GetActorLocation()) : BIG_NUMBER;
}

FVector AQREnemyBase::GetPlanarDirectionToTarget() const
{
	const AQRPlayerPawn* Player = TargetPlayer.Get();
	if (!IsValid(Player))
	{
		return FVector::ZeroVector;
	}
	FVector Direction = Player->GetActorLocation() - GetActorLocation();
	Direction.Z = 0.0f;
	return Direction.GetSafeNormal();
}

float AQREnemyBase::GetWorldTimeSeconds() const
{
	return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
}

void AQREnemyBase::SetCollisionRadius(const float Radius)
{
	Collision->SetSphereRadius(FMath::Max(1.0f, Radius));
}

void AQREnemyBase::SetPresentationEmissiveStrength(const float Strength)
{
	PresentationEmissiveStrength = FMath::Max(0.0f, Strength);
	if (DynamicMaterial && !GetWorldTimerManager().IsTimerActive(HitFlashTimer))
	{
		DynamicMaterial->SetScalarParameterValue(TEXT("EmissiveStrength"), PresentationEmissiveStrength);
	}
}

void AQREnemyBase::AcquireTargetPlayer()
{
	TargetRefreshRemaining = 0.5f;
	TargetPlayer.Reset();
	if (UWorld* World = GetWorld())
	{
		if (const APlayerController* PlayerController = World->GetFirstPlayerController())
		{
			TargetPlayer = Cast<AQRPlayerPawn>(PlayerController->GetPawn());
		}
	}
}

void AQREnemyBase::FindAndRegisterWaveDirector()
{
	if (!GetWorld() || WaveDirector.IsValid() || IsDead())
	{
		return;
	}

	for (TActorIterator<AQRWaveDirector> It(GetWorld()); It; ++It)
	{
		SetWaveDirector(*It);
		return;
	}

	if (!GetWorldTimerManager().IsTimerActive(DirectorRegistrationTimer))
	{
		GetWorldTimerManager().SetTimer(
			DirectorRegistrationTimer,
			this,
			&AQREnemyBase::FindAndRegisterWaveDirector,
			0.5f,
			true);
	}
}

void AQREnemyBase::ResolveVisualMesh()
{
	if (!Mesh->GetStaticMesh() && !EnemyMeshAsset.IsNull())
	{
		Mesh->SetStaticMesh(EnemyMeshAsset.LoadSynchronous());
	}
}

void AQREnemyBase::FlashOnHit()
{
	if (!DynamicMaterial)
	{
		return;
	}
	// The generated master material exposes EmissiveStrength (not a HitFlash
	// switch), so drive that real parameter for a visible 0.06 s hit flash.
	DynamicMaterial->SetScalarParameterValue(
		TEXT("EmissiveStrength"),
		FMath::Max(12.0f, DefaultEmissiveStrength * 2.75f));
	GetWorldTimerManager().SetTimer(HitFlashTimer, this, &AQREnemyBase::ClearHitFlash, 0.06f, false);
}

void AQREnemyBase::ClearHitFlash()
{
	if (DynamicMaterial)
	{
		DynamicMaterial->SetScalarParameterValue(TEXT("EmissiveStrength"), PresentationEmissiveStrength);
	}
}

void AQREnemyBase::DropEnergyShard()
{
	if (!GetWorld() || ExperienceValue <= 0 || !EnergyShardClass)
	{
		return;
	}

	FTransform SpawnTransform(GetActorRotation(), GetActorLocation() + FVector(0.0f, 0.0f, 28.0f));
	AQREnergyShard* Shard = GetWorld()->SpawnActorDeferred<AQREnergyShard>(
		EnergyShardClass,
		SpawnTransform,
		this,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Shard)
	{
		Shard->InitializeShard(ExperienceValue);
		Shard->FinishSpawning(SpawnTransform);
	}
}

void AQREnemyBase::FinalizeDeath()
{
	Destroy();
}

FVector AQREnemyBase::ComputeSeparationVelocity() const
{
	if (!GetWorld() || SeparationRadius <= UE_SMALL_NUMBER)
	{
		return FVector::ZeroVector;
	}

	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjectQuery;
	ObjectQuery.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(QREnemySeparation), false, this);
	GetWorld()->OverlapMultiByObjectType(
		Overlaps,
		GetActorLocation(),
		FQuat::Identity,
		ObjectQuery,
		FCollisionShape::MakeSphere(SeparationRadius),
		QueryParams);

	FVector Separation = FVector::ZeroVector;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const AQREnemyBase* OtherEnemy = Cast<AQREnemyBase>(Overlap.GetActor());
		if (!IsValid(OtherEnemy) || OtherEnemy == this || OtherEnemy->IsDead())
		{
			continue;
		}

		FVector Away = GetActorLocation() - OtherEnemy->GetActorLocation();
		Away.Z = 0.0f;
		const float Distance = Away.Size();
		if (Distance > UE_SMALL_NUMBER && Distance < SeparationRadius)
		{
			const float Weight = 1.0f - (Distance / SeparationRadius);
			Separation += Away / Distance * Weight;
		}
	}
	return Separation.GetClampedToMaxSize(1.0f) * SeparationStrength;
}

FVector AQREnemyBase::ComputeBoundarySteering() const
{
	const FVector Location = GetActorLocation();
	const FVector2D Local(Location.X, Location.Y);
	const float SafeRadius = FMath::Max(100.0f, ArenaCircumradius - 140.0f);
	if (Local.SizeSquared() < FMath::Square(SafeRadius))
	{
		return FVector::ZeroVector;
	}
	return FVector(-Local.X, -Local.Y, 0.0f).GetSafeNormal() * (MoveSpeed + SeparationStrength);
}

void AQREnemyBase::EnforceArenaBounds()
{
	FVector Location = GetActorLocation();
	const float Circumradius = FMath::Max(200.0f, ArenaCircumradius - 70.0f);
	const float Apothem = Circumradius * FMath::Cos(PI / 8.0f);
	const float DiagonalLimit = Apothem * FMath::Sqrt(2.0f);

	float X = FMath::Clamp(Location.X, -Apothem, Apothem);
	float Y = FMath::Clamp(Location.Y, -Apothem, Apothem);
	const float Diagonal = FMath::Abs(X) + FMath::Abs(Y);
	if (Diagonal > DiagonalLimit && Diagonal > UE_SMALL_NUMBER)
	{
		const float Scale = DiagonalLimit / Diagonal;
		X *= Scale;
		Y *= Scale;
	}

	if (!FMath::IsNearlyEqual(X, Location.X) || !FMath::IsNearlyEqual(Y, Location.Y))
	{
		Location.X = X;
		Location.Y = Y;
		SetActorLocation(Location, false);
	}
}
