#include "QRPlayerPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Controller.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "QRAudioSubsystem.h"
#include "QRCombatFeedbackSubsystem.h"
#include "QRGameInstance.h"
#include "QRHealthComponent.h"
#include "QRProjectile.h"
#include "TimerManager.h"

namespace QRPlayerNames
{
	const FName TeamPlayer(TEXT("Team.Player"));
	const FName TeamBoss(TEXT("Team.Boss"));
	const FName Boss(TEXT("Boss"));
}

AQRPlayerPawn::AQRPlayerPawn()
{
	PrimaryActorTick.bCanEverTick = true;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(45.0f);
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

	Movement = CreateDefaultSubobject<UFloatingPawnMovement>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->MaxSpeed = BaseMoveSpeed;
	Movement->Acceleration = 6500.0f;
	Movement->Deceleration = 8000.0f;
	Movement->TurningBoost = 8.0f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(Collision);
	CameraBoom->TargetArmLength = 1150.0f;
	CameraBoom->SetRelativeRotation(FRotator(-65.0f, 0.0f, 0.0f));
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bUsePawnControlRotation = false;
	CameraBoom->SetUsingAbsoluteRotation(true);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;

	Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
	Muzzle->SetupAttachment(Collision);
	Muzzle->SetRelativeLocation(FVector(70.0f, 0.0f, 0.0f));

	HealthComponent = CreateDefaultSubobject<UQRHealthComponent>(TEXT("Health"));

	PlayerMeshAsset = TSoftObjectPtr<UStaticMesh>(
		FSoftObjectPath(TEXT("/Game/Meshes/Characters/SM_Player_ArcCore.SM_Player_ArcCore")));
	ProjectileClass = AQRProjectile::StaticClass();
	Tags.AddUnique(QRPlayerNames::TeamPlayer);
}

void AQRPlayerPawn::BeginPlay()
{
	Super::BeginPlay();

	ResolveVisualMesh();
	DynamicMaterial = Mesh->CreateAndSetMaterialInstanceDynamic(0);
	if (DynamicMaterial)
	{
		DefaultEmissiveStrength = DynamicMaterial->K2_GetScalarParameterValue(TEXT("EmissiveStrength"));
	}
	HealthComponent->Initialize(BaseMaxHealth);
	if (const UQRGameInstance* GameInstance = Cast<UQRGameInstance>(GetGameInstance());
		GameInstance && GameInstance->IsSmokeTest())
	{
		// Packaged smoke still receives every real enemy/Boss hit, but with the
		// specification's 90 percent mitigation so the full run can finish.
		HealthComponent->SetBaseDamageReduction(0.90f);
	}
	HealthComponent->OnDeath.AddUObject(this, &AQRPlayerPawn::HandleDeath);
	Movement->MaxSpeed = BaseMoveSpeed;
	OnCooldownsChanged.Broadcast(0.0f, 0.0f);
}

void AQRPlayerPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HealthComponent->OnDeath.RemoveAll(this);
	GetWorldTimerManager().ClearTimer(PulseDilationTimer);
	if (bPulseDilationActive)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, PulsePreviousTimeDilation);
		bPulseDilationActive = false;
	}
	Super::EndPlay(EndPlayReason);
}

void AQRPlayerPawn::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateInvulnerability();
	UpdateDash(DeltaSeconds);
	ApplyMovement(DeltaSeconds);
	UpdateAim(DeltaSeconds);
	UpdateFiring(DeltaSeconds);

	const float DashRemaining = GetDashCooldownRemaining();
	const float PulseRemaining = GetPulseCooldownRemaining();
	if (!FMath::IsNearlyEqual(DashRemaining, PreviousBroadcastDashCooldown, 0.01f)
		|| !FMath::IsNearlyEqual(PulseRemaining, PreviousBroadcastPulseCooldown, 0.01f))
	{
		PreviousBroadcastDashCooldown = DashRemaining;
		PreviousBroadcastPulseCooldown = PulseRemaining;
		OnCooldownsChanged.Broadcast(DashRemaining, PulseRemaining);
	}
}

void AQRPlayerPawn::SetMoveInput(const FVector2D Value)
{
	MoveInput = Value.GetClampedToMaxSize(1.0f);
}

void AQRPlayerPawn::SetAimWorldPoint(const FVector Point)
{
	FVector Direction = Point - GetActorLocation();
	Direction.Z = 0.0f;
	if (!Direction.IsNearlyZero())
	{
		LastAimDirection = Direction.GetSafeNormal();
	}
}

void AQRPlayerPawn::SetAimDirection(const FVector2D Value)
{
	if (Value.SizeSquared() < FMath::Square(0.22f))
	{
		return;
	}

	const FVector Direction(Value.Y, Value.X, 0.0f);
	if (!Direction.IsNearlyZero())
	{
		LastAimDirection = Direction.GetSafeNormal();
	}
}

void AQRPlayerPawn::SetFireHeld(const bool bHeld)
{
	if (bHeld && !bFireHeld)
	{
		FireCooldownRemaining = 0.0f;
	}
	bFireHeld = bHeld;
}

void AQRPlayerPawn::TryDash()
{
	if (bIsDashing || HealthComponent->IsDead() || GetDashCooldownRemaining() > 0.0f)
	{
		return;
	}

	FVector RequestedDirection(MoveInput.Y, MoveInput.X, 0.0f);
	if (RequestedDirection.IsNearlyZero())
	{
		RequestedDirection = LastAimDirection;
	}
	DashDirection = RequestedDirection.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	bIsDashing = true;
	DashElapsed = 0.0f;
	// Col.B isolates the ArcCore's central crystal in the generated mesh.
	SetPlayerEmissiveStrength(FMath::Max(12.0f, DefaultEmissiveStrength * 2.5f));
	Movement->StopMovementImmediately();

	const float CurrentTime = GetWorld()->GetTimeSeconds();
	DashCooldownEndTime = CurrentTime + BaseDashCooldown * FMath::Pow(0.85f, GetUpgradeLevel(EQRUpgradeId::UPG_DASH_CD));
	InvulnerabilityEndTime = FMath::Max(InvulnerabilityEndTime, CurrentTime + DashInvulnerabilityDuration);
	HealthComponent->SetInvulnerable(true);
	if (UQRGameInstance* GI = Cast<UQRGameInstance>(GetGameInstance()))
	{
		if (UQRAudioSubsystem* Audio = GI->GetSubsystem<UQRAudioSubsystem>()) Audio->PlaySFX2D(TEXT("Player_Dash"));
	}
}

void AQRPlayerPawn::TryRadialPulse()
{
	if (HealthComponent->IsDead() || GetPulseCooldownRemaining() > 0.0f)
	{
		return;
	}

	PulseCooldownEndTime = GetWorld()->GetTimeSeconds()
		+ BasePulseCooldown * FMath::Pow(0.85f, GetUpgradeLevel(EQRUpgradeId::UPG_PULSE_CD));
	ApplyAreaDamage(PulseRadius, PulseDamage, 300.0f, true);
	if (UQRGameInstance* GI = Cast<UQRGameInstance>(GetGameInstance()))
	{
		if (UQRAudioSubsystem* Audio = GI->GetSubsystem<UQRAudioSubsystem>()) Audio->PlaySFXAtLocation(TEXT("Explosion"), GetActorLocation(), 0.8f);
	}

	if (!bPulseDilationActive)
	{
		PulsePreviousTimeDilation = UGameplayStatics::GetGlobalTimeDilation(this);
		bPulseDilationActive = true;
		constexpr float PulseTimeDilation = 0.35f;
		UGameplayStatics::SetGlobalTimeDilation(this, PulseTimeDilation);
		GetWorldTimerManager().SetTimer(
			PulseDilationTimer,
			this,
			&AQRPlayerPawn::RestorePulseTimeDilation,
			0.08f * PulseTimeDilation,
			false);
	}
}

void AQRPlayerPawn::ApplyUpgrade(const EQRUpgradeId UpgradeId)
{
	if (HealthComponent->IsDead())
	{
		return;
	}

	const int32 OldLevel = GetUpgradeLevel(UpgradeId);
	if (OldLevel >= GetUpgradeMaxLevel(UpgradeId))
	{
		return;
	}
	UpgradeLevels.Add(UpgradeId, OldLevel + 1);

	if (UpgradeId == EQRUpgradeId::UPG_MOVE_SPEED)
	{
		Movement->MaxSpeed = BaseMoveSpeed * (1.0f + 0.10f * GetUpgradeLevel(UpgradeId));
	}
	else if (UpgradeId == EQRUpgradeId::UPG_MAX_HP)
	{
		const float PreviousHealth = HealthComponent->GetHealth();
		const float NewMaxHealth = HealthComponent->GetMaxHealth() + 25.0f;
		const float DesiredHealth = FMath::Min(NewMaxHealth, PreviousHealth + 25.0f);
		HealthComponent->Initialize(NewMaxHealth);
		if (DesiredHealth < NewMaxHealth)
		{
			FQRDamageSpec Adjustment;
			Adjustment.Damage = NewMaxHealth - DesiredHealth;
			Adjustment.bCanCrit = false;
			HealthComponent->ApplyDamage(Adjustment);
		}
		UpdateInvulnerability();
	}
}

void AQRPlayerPawn::AddExperience(const int32 Amount)
{
	if (Amount <= 0 || PlayerLevel >= 4 || HealthComponent->IsDead())
	{
		return;
	}

	Experience += Amount;
	while (PlayerLevel < 4)
	{
		const int32 Requirement = GetExperienceRequirement(PlayerLevel);
		if (Experience < Requirement)
		{
			break;
		}
		Experience -= Requirement;
		++PlayerLevel;
		OnLevelUpRequested.Broadcast(PlayerLevel);
	}
	OnExperienceChanged.Broadcast(Experience, PlayerLevel);
}

FQRDamageResult AQRPlayerPawn::ReceivePlayerDamage(const float InDamage, AActor* Source)
{
	UpdateInvulnerability();

	FQRDamageSpec DamageSpec;
	DamageSpec.Damage = FMath::Max(0.0f, InDamage);
	DamageSpec.bCanCrit = false;
	DamageSpec.bInvulnerable = IsInvulnerable();
	DamageSpec.SourceTeam = EQRTeam::Enemy;
	DamageSpec.SourceActor = Source;
	if (const APawn* SourcePawn = Cast<APawn>(Source))
	{
		DamageSpec.InstigatorController = SourcePawn->GetController();
	}

	FQRDamageResult Result = HealthComponent->ApplyDamage(DamageSpec);
	if (Result.AppliedDamage > 0.0f)
	{
		InvulnerabilityEndTime = GetWorld()->GetTimeSeconds() + DamageInvulnerabilityDuration;
		HealthComponent->SetInvulnerable(true);
		if (UQRGameInstance* GI = Cast<UQRGameInstance>(GetGameInstance()))
		{
			GI->RecordDamageTaken(Result.AppliedDamage);
			if (UQRAudioSubsystem* Audio = GI->GetSubsystem<UQRAudioSubsystem>()) Audio->PlaySFX2D(TEXT("Player_Hurt"));
		}
		if (UQRCombatFeedbackSubsystem* Feedback = GetWorld()->GetSubsystem<UQRCombatFeedbackSubsystem>())
		{
			Feedback->SpawnBurst(GetActorLocation(), EQRTeam::Enemy, 8);
			Feedback->RequestCameraShake(0.9f);
		}
	}
	return Result;
}

bool AQRPlayerPawn::IsInvulnerable() const
{
	const UWorld* World = GetWorld();
	return HealthComponent->IsInvulnerable()
		|| (World && World->GetTimeSeconds() < InvulnerabilityEndTime);
}

float AQRPlayerPawn::GetDashCooldownRemaining() const
{
	const UWorld* World = GetWorld();
	return World ? FMath::Max(0.0f, DashCooldownEndTime - World->GetTimeSeconds()) : 0.0f;
}

float AQRPlayerPawn::GetPulseCooldownRemaining() const
{
	const UWorld* World = GetWorld();
	return World ? FMath::Max(0.0f, PulseCooldownEndTime - World->GetTimeSeconds()) : 0.0f;
}

float AQRPlayerPawn::GetCurrentAttackDamage() const
{
	const float DamageBonus = 1.0f + 0.20f * GetUpgradeLevel(EQRUpgradeId::UPG_DAMAGE);
	const float SizeDamageBonus = 1.0f + 0.05f * GetUpgradeLevel(EQRUpgradeId::UPG_PROJECTILE_SIZE);
	return BaseAttackDamage * DamageBonus * SizeDamageBonus * GetSmokeDamageMultiplier();
}

float AQRPlayerPawn::GetCurrentFireInterval() const
{
	return BaseFireInterval * FMath::Pow(0.88f, GetUpgradeLevel(EQRUpgradeId::UPG_FIRE_RATE));
}

float AQRPlayerPawn::GetPickupRadius() const
{
	return 180.0f + 250.0f * GetUpgradeLevel(EQRUpgradeId::UPG_MAGNET);
}

int32 AQRPlayerPawn::GetUpgradeLevel(const EQRUpgradeId UpgradeId) const
{
	if (const int32* Level = UpgradeLevels.Find(UpgradeId))
	{
		return *Level;
	}
	return 0;
}

void AQRPlayerPawn::ApplyMovement(const float DeltaSeconds)
{
	if (bIsDashing || HealthComponent->IsDead())
	{
		return;
	}

	const FVector WorldMove(MoveInput.Y, MoveInput.X, 0.0f);
	if (!WorldMove.IsNearlyZero())
	{
		AddMovementInput(WorldMove.GetSafeNormal(), FMath::Min(1.0f, MoveInput.Size()));
	}
}

void AQRPlayerPawn::UpdateAim(const float DeltaSeconds)
{
	if (LastAimDirection.IsNearlyZero())
	{
		return;
	}

	const FRotator TargetRotation(0.0f, LastAimDirection.Rotation().Yaw, 0.0f);
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), TargetRotation, DeltaSeconds, 18.0f));
}

void AQRPlayerPawn::UpdateDash(const float DeltaSeconds)
{
	if (!bIsDashing)
	{
		return;
	}

	const float SafeDuration = FMath::Max(DashDuration, UE_SMALL_NUMBER);
	const float StepTime = FMath::Min(DeltaSeconds, SafeDuration - DashElapsed);
	FHitResult Hit;
	AddActorWorldOffset(DashDirection * (DashDistance / SafeDuration) * StepTime, true, &Hit);
	DashElapsed += StepTime;
	if (Hit.bBlockingHit || DashElapsed >= SafeDuration - UE_SMALL_NUMBER)
	{
		EndDash();
	}
}

void AQRPlayerPawn::UpdateFiring(const float DeltaSeconds)
{
	FireCooldownRemaining = FMath::Max(0.0f, FireCooldownRemaining - DeltaSeconds);
	if (!bFireHeld || bIsDashing || HealthComponent->IsDead() || FireCooldownRemaining > 0.0f)
	{
		return;
	}

	FireProjectile();
	FireCooldownRemaining = GetCurrentFireInterval();
}

void AQRPlayerPawn::UpdateInvulnerability()
{
	if (!GetWorld() || HealthComponent->IsDead())
	{
		return;
	}
	HealthComponent->SetInvulnerable(GetWorld()->GetTimeSeconds() < InvulnerabilityEndTime);
}

void AQRPlayerPawn::FireProjectile()
{
	if (!GetWorld())
	{
		return;
	}

	TSubclassOf<AQRProjectile> ClassToSpawn = ProjectileClass;
	if (!ClassToSpawn)
	{
		ClassToSpawn = AQRProjectile::StaticClass();
	}
	const FVector SpawnLocation = GetActorLocation() + LastAimDirection * 70.0f;
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.Instigator = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AQRProjectile* Projectile = GetWorld()->SpawnActor<AQRProjectile>(
		ClassToSpawn,
		SpawnLocation,
		LastAimDirection.Rotation(),
		SpawnParameters);
	if (!Projectile)
	{
		return;
	}

	const int32 SizeLevel = GetUpgradeLevel(EQRUpgradeId::UPG_PROJECTILE_SIZE);
	Projectile->InitializeProjectile(
		EQRTeam::Player,
		GetCurrentAttackDamage(),
		GetUpgradeLevel(EQRUpgradeId::UPG_PIERCE),
		true,
		GetUpgradeLevel(EQRUpgradeId::UPG_SPLIT),
		FMath::Clamp(BaseCritChance + 0.08f * GetUpgradeLevel(EQRUpgradeId::UPG_CRIT), 0.0f, 1.0f),
		CritMultiplier,
		FMath::Pow(1.20f, SizeLevel),
		ProjectileLifetime);
	Projectile->Launch(LastAimDirection, ProjectileSpeed);
	if (UQRGameInstance* GI = Cast<UQRGameInstance>(GetGameInstance()))
	{
		if (UQRAudioSubsystem* Audio = GI->GetSubsystem<UQRAudioSubsystem>()) Audio->PlaySFXAtLocation(TEXT("Player_Shot"), SpawnLocation, 0.7f);
	}
	OnProjectileFired.Broadcast(Projectile);
}

void AQRPlayerPawn::EndDash()
{
	if (!bIsDashing)
	{
		return;
	}
	bIsDashing = false;
	DashElapsed = 0.0f;
	SetPlayerEmissiveStrength(DefaultEmissiveStrength);
	if (GetUpgradeLevel(EQRUpgradeId::UPG_DASH_BLAST) > 0)
	{
		ApplyAreaDamage(220.0f, 20.0f, 0.0f, false);
	}
	OnDashFinished.Broadcast();
}

void AQRPlayerPawn::ApplyAreaDamage(
	const float Radius,
	const float InDamage,
	const float KnockbackDistance,
	const bool bInterruptWindup)
{
	if (!GetWorld())
	{
		return;
	}

	FCollisionObjectQueryParams ObjectQuery;
	ObjectQuery.AddObjectTypesToQuery(ECC_Pawn);
	ObjectQuery.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(QRPlayerAreaDamage), false, this);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(
		Overlaps,
		GetActorLocation(),
		FQuat::Identity,
		ObjectQuery,
		FCollisionShape::MakeSphere(Radius),
		QueryParams);

	TSet<TWeakObjectPtr<AActor>> ProcessedActors;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!IsValid(Target) || Target == this || Target->ActorHasTag(QRPlayerNames::TeamPlayer))
		{
			continue;
		}
		const TWeakObjectPtr<AActor> WeakTarget(Target);
		if (ProcessedActors.Contains(WeakTarget))
		{
			continue;
		}
		ProcessedActors.Add(WeakTarget);

		UQRHealthComponent* TargetHealth = Target->FindComponentByClass<UQRHealthComponent>();
		if (!TargetHealth)
		{
			continue;
		}

		FQRDamageSpec DamageSpec;
		DamageSpec.Damage = InDamage * GetSmokeDamageMultiplier();
		DamageSpec.bCanCrit = false;
		DamageSpec.SourceTeam = EQRTeam::Player;
		DamageSpec.SourceActor = this;
		DamageSpec.InstigatorController = GetController();
		const FQRDamageResult Result = TargetHealth->ApplyDamage(DamageSpec);
		if (Result.bBlocked)
		{
			continue;
		}
		if (UQRCombatFeedbackSubsystem* Feedback = GetWorld()->GetSubsystem<UQRCombatFeedbackSubsystem>())
		{
			Feedback->ReportHit(Target->GetActorLocation(), Result, EQRTeam::Player);
		}

		if (bInterruptWindup)
		{
			OnRadialPulseHit.Broadcast(Target);
			for (const FName FunctionName : { FName(TEXT("InterruptTelegraph")), FName(TEXT("InterruptAttackWindup")) })
			{
				if (UFunction* Function = Target->FindFunction(FunctionName); Function && Function->ParmsSize == 0)
				{
					Target->ProcessEvent(Function, nullptr);
					break;
				}
			}
		}

		const bool bIsBoss = Target->ActorHasTag(QRPlayerNames::Boss)
			|| Target->ActorHasTag(QRPlayerNames::TeamBoss)
			|| Target->GetClass()->GetName().Contains(TEXT("Boss"));
		if (KnockbackDistance > 0.0f && !bIsBoss)
		{
			FVector Away = Target->GetActorLocation() - GetActorLocation();
			Away.Z = 0.0f;
			if (!Away.IsNearlyZero())
			{
				FHitResult KnockbackHit;
				Target->AddActorWorldOffset(Away.GetSafeNormal() * KnockbackDistance, true, &KnockbackHit);
			}
		}
	}
}

float AQRPlayerPawn::GetSmokeDamageMultiplier() const
{
	const UQRGameInstance* GameInstance = Cast<UQRGameInstance>(GetGameInstance());
	return GameInstance && GameInstance->IsSmokeTest() ? 4.0f : 1.0f;
}

void AQRPlayerPawn::RestorePulseTimeDilation()
{
	if (!bPulseDilationActive)
	{
		return;
	}
	UGameplayStatics::SetGlobalTimeDilation(this, PulsePreviousTimeDilation);
	bPulseDilationActive = false;
}

void AQRPlayerPawn::ResolveVisualMesh()
{
	UStaticMesh* ResolvedMesh = nullptr;
	if (!PlayerMeshAsset.IsNull())
	{
		const FSoftObjectPath MeshPath = PlayerMeshAsset.ToSoftObjectPath();
		if (FPackageName::DoesPackageExist(MeshPath.GetLongPackageName()))
		{
			ResolvedMesh = PlayerMeshAsset.LoadSynchronous();
		}
	}

	if (ResolvedMesh)
	{
		Mesh->SetStaticMesh(ResolvedMesh);
		Mesh->SetRelativeScale3D(FVector::OneVector);
	}
	else
	{
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		Mesh->SetRelativeScale3D(FVector(0.90f));
	}
}

void AQRPlayerPawn::SetPlayerEmissiveStrength(const float Strength)
{
	if (DynamicMaterial)
	{
		DynamicMaterial->SetScalarParameterValue(TEXT("EmissiveStrength"), FMath::Max(0.0f, Strength));
	}
}

void AQRPlayerPawn::HandleDeath(AActor* DeadActor)
{
	bFireHeld = false;
	MoveInput = FVector2D::ZeroVector;
	bIsDashing = false;
	SetPlayerEmissiveStrength(DefaultEmissiveStrength);
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	OnPlayerDefeated.Broadcast();
}

int32 AQRPlayerPawn::GetUpgradeMaxLevel(const EQRUpgradeId UpgradeId)
{
	switch (UpgradeId)
	{
	case EQRUpgradeId::UPG_DAMAGE:
	case EQRUpgradeId::UPG_FIRE_RATE:
	case EQRUpgradeId::UPG_CRIT:
	case EQRUpgradeId::UPG_DASH_CD:
	case EQRUpgradeId::UPG_PULSE_CD:
		return 3;
	case EQRUpgradeId::UPG_PIERCE:
	case EQRUpgradeId::UPG_SPLIT:
	case EQRUpgradeId::UPG_MAX_HP:
	case EQRUpgradeId::UPG_MAGNET:
	case EQRUpgradeId::UPG_PROJECTILE_SIZE:
	case EQRUpgradeId::UPG_MOVE_SPEED:
		return 2;
	case EQRUpgradeId::UPG_DASH_BLAST:
		return 1;
	default:
		return 0;
	}
}

int32 AQRPlayerPawn::GetExperienceRequirement(const int32 InLevel)
{
	switch (InLevel)
	{
	case 1:
		return 20;
	case 2:
		return 45;
	case 3:
		return 80;
	default:
		return MAX_int32;
	}
}
