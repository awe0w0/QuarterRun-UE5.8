#include "QRProjectile.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Misc/PackageName.h"
#include "QRCombatFeedbackSubsystem.h"
#include "QRGameInstance.h"
#include "QRHealthComponent.h"

namespace QRProjectileNames
{
	const FName TeamPlayer(TEXT("Team.Player"));
	const FName TeamEnemy(TEXT("Team.Enemy"));
}

AQRProjectile::AQRProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	InitialLifeSpan = 2.0f;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(12.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetGenerateOverlapEvents(true);
	Collision->SetNotifyRigidBodyCollision(true);
	Collision->BodyInstance.bUseCCD = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->UpdatedComponent = Collision;
	ProjectileMovement->InitialSpeed = 2400.0f;
	ProjectileMovement->MaxSpeed = 2400.0f;
	ProjectileMovement->ProjectileGravityScale = 0.0f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bShouldBounce = false;

	ProjectileMeshAsset = TSoftObjectPtr<UStaticMesh>(
		FSoftObjectPath(TEXT("/Game/Meshes/VFX/SM_VFX_Shard.SM_VFX_Shard")));

	Collision->OnComponentBeginOverlap.AddDynamic(this, &AQRProjectile::HandleOverlap);
	Collision->OnComponentHit.AddDynamic(this, &AQRProjectile::HandleBlockingHit);
}

void AQRProjectile::BeginPlay()
{
	Super::BeginPlay();

	ResolveVisualMesh();
	if (AActor* OwnerActor = GetOwner())
	{
		Collision->IgnoreActorWhenMoving(OwnerActor, true);
	}
	if (APawn* InstigatorPawn = GetInstigator())
	{
		Collision->IgnoreActorWhenMoving(InstigatorPawn, true);
	}
}

void AQRProjectile::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bSmokeEnemyProjectileRegistered)
	{
		if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
		{
			GameInstance->UnregisterSmokeEnemyProjectile();
		}
		bSmokeEnemyProjectileRegistered = false;
	}
	Super::EndPlay(EndPlayReason);
}

void AQRProjectile::InitializeProjectile(
	const EQRTeam InTeam,
	const float InDamage,
	const int32 InPierceRemaining,
	const bool bInCanCrit,
	const int32 InSplitLevel,
	const float InCritChance,
	const float InCritMultiplier,
	const float InSizeMultiplier,
	const float InLifetime)
{
	Team = InTeam;
	Damage = FMath::Max(0.0f, InDamage);
	PierceRemaining = FMath::Max(0, InPierceRemaining);
	bCanCrit = bInCanCrit;
	SplitLevel = FMath::Max(0, InSplitLevel);
	CritChance = FMath::Clamp(InCritChance, 0.0f, 1.0f);
	CritMultiplier = FMath::Max(1.0f, InCritMultiplier);
	SizeMultiplier = FMath::Max(0.1f, InSizeMultiplier);
	SetLifeSpan(FMath::Max(0.05f, InLifetime));

	Collision->SetSphereRadius(12.0f * SizeMultiplier, true);
	Mesh->SetRelativeScale3D(FVector(0.24f * SizeMultiplier));

	Tags.Remove(QRProjectileNames::TeamPlayer);
	Tags.Remove(QRProjectileNames::TeamEnemy);
	if (Team == EQRTeam::Player)
	{
		Tags.AddUnique(QRProjectileNames::TeamPlayer);
	}
	else if (Team == EQRTeam::Enemy)
	{
		Tags.AddUnique(QRProjectileNames::TeamEnemy);
		if (!bSmokeEnemyProjectileRegistered)
		{
			if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>(); GameInstance && GameInstance->IsSmokeTest())
			{
				GameInstance->RegisterSmokeEnemyProjectile();
				bSmokeEnemyProjectileRegistered = true;
			}
		}
	}
}

void AQRProjectile::Launch(const FVector& WorldDirection, const float Speed)
{
	const FVector Direction = WorldDirection.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	LaunchSpeed = FMath::Max(1.0f, Speed);
	ProjectileMovement->InitialSpeed = LaunchSpeed;
	ProjectileMovement->MaxSpeed = LaunchSpeed;
	ProjectileMovement->Velocity = Direction * LaunchSpeed;
	SetActorRotation(Direction.Rotation());
	ProjectileMovement->Activate(true);
}

void AQRProjectile::HandleOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!IsValid(OtherActor) || OtherActor == this || OtherActor == GetOwner() || OtherActor == GetInstigator())
	{
		return;
	}

	TryApplyDamage(OtherActor, SweepResult);
}

void AQRProjectile::HandleBlockingHit(
	UPrimitiveComponent* HitComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	if (IsValid(OtherActor) && TryApplyDamage(OtherActor, Hit))
	{
		return;
	}

	if (OtherActor == GetOwner() || OtherActor == GetInstigator())
	{
		return;
	}

	const FVector ImpactLocation = Hit.ImpactPoint.IsNearlyZero() ? GetActorLocation() : FVector(Hit.ImpactPoint);
	OnWorldImpact.Broadcast(ImpactLocation);
	if (UQRCombatFeedbackSubsystem* Feedback = GetWorld() ? GetWorld()->GetSubsystem<UQRCombatFeedbackSubsystem>() : nullptr)
	{
		Feedback->SpawnBurst(ImpactLocation, Team, 5);
	}
	Destroy();
}

bool AQRProjectile::TryApplyDamage(AActor* OtherActor, const FHitResult& Hit)
{
	if (!IsValid(OtherActor))
	{
		return false;
	}

	const TWeakObjectPtr<AActor> WeakOther(OtherActor);
	if (HitActors.Contains(WeakOther))
	{
		return true;
	}

	UQRHealthComponent* TargetHealth = OtherActor->FindComponentByClass<UQRHealthComponent>();
	if (!TargetHealth)
	{
		return false;
	}

	const EQRTeam TargetTeam = ResolveActorTeam(OtherActor);
	if (Team != EQRTeam::Neutral && TargetTeam == Team)
	{
		return true;
	}

	HitActors.Add(WeakOther);

	AActor* SourceActor = GetInstigator() ? static_cast<AActor*>(GetInstigator()) : GetOwner();
	AController* SourceController = nullptr;
	if (const APawn* SourcePawn = Cast<APawn>(SourceActor))
	{
		SourceController = SourcePawn->GetController();
	}

	FQRDamageSpec DamageSpec;
	DamageSpec.Damage = Damage;
	DamageSpec.CritChance = CritChance;
	DamageSpec.CritMultiplier = CritMultiplier;
	DamageSpec.bCanCrit = bCanCrit;
	DamageSpec.SourceTeam = Team;
	DamageSpec.SourceActor = SourceActor;
	DamageSpec.InstigatorController = SourceController;

	const FQRDamageResult Result = TargetHealth->ApplyDamage(DamageSpec);
	OnDamageApplied.Broadcast(OtherActor, Result);
	const FVector HitLocation = Hit.ImpactPoint.IsNearlyZero() ? OtherActor->GetActorLocation() : FVector(Hit.ImpactPoint);
	if (UQRCombatFeedbackSubsystem* Feedback = GetWorld() ? GetWorld()->GetSubsystem<UQRCombatFeedbackSubsystem>() : nullptr)
	{
		Feedback->ReportHit(HitLocation, Result, Team);
	}

	if (!Result.bBlocked)
	{
		SpawnSplitProjectiles(OtherActor, HitLocation);
	}

	if (PierceRemaining > 0)
	{
		--PierceRemaining;
	}
	else
	{
		Destroy();
	}

	return true;
}

void AQRProjectile::SpawnSplitProjectiles(AActor* HitActor, const FVector& HitLocation)
{
	if (SplitLevel <= 0 || !GetWorld() || Damage <= UE_SMALL_NUMBER)
	{
		return;
	}

	FVector Forward = ProjectileMovement->Velocity.GetSafeNormal2D();
	if (Forward.IsNearlyZero())
	{
		Forward = GetActorForwardVector().GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	}

	constexpr float SplitAngleDegrees = 24.0f;
	for (const float Angle : { -SplitAngleDegrees, SplitAngleDegrees })
	{
		const FVector Direction = Forward.RotateAngleAxis(Angle, FVector::UpVector).GetSafeNormal();
		const FVector SpawnLocation = HitLocation + Direction * (30.0f * SizeMultiplier);
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = GetOwner();
		SpawnParameters.Instigator = GetInstigator();
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		AQRProjectile* Child = GetWorld()->SpawnActor<AQRProjectile>(GetClass(), SpawnLocation, Direction.Rotation(), SpawnParameters);
		if (!Child)
		{
			continue;
		}

		Child->InitializeProjectile(
			Team,
			Damage * 0.55f,
			0,
			bCanCrit,
			SplitLevel - 1,
			CritChance,
			CritMultiplier,
			SizeMultiplier * 0.80f,
			GetLifeSpan() > 0.0f ? GetLifeSpan() : 1.25f);
		Child->HitActors.Add(TWeakObjectPtr<AActor>(HitActor));
		Child->Launch(Direction, LaunchSpeed);
	}
}

void AQRProjectile::ResolveVisualMesh()
{
	UStaticMesh* ResolvedMesh = nullptr;
	if (!ProjectileMeshAsset.IsNull())
	{
		const FSoftObjectPath MeshPath = ProjectileMeshAsset.ToSoftObjectPath();
		if (FPackageName::DoesPackageExist(MeshPath.GetLongPackageName()))
		{
			ResolvedMesh = ProjectileMeshAsset.LoadSynchronous();
		}
	}

	if (!ResolvedMesh)
	{
		ResolvedMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	}

	Mesh->SetStaticMesh(ResolvedMesh);
	Mesh->SetRelativeScale3D(FVector(0.24f * SizeMultiplier));
}

EQRTeam AQRProjectile::ResolveActorTeam(const AActor* Actor)
{
	if (!Actor)
	{
		return EQRTeam::Neutral;
	}
	if (Actor->ActorHasTag(QRProjectileNames::TeamPlayer))
	{
		return EQRTeam::Player;
	}
	if (Actor->ActorHasTag(QRProjectileNames::TeamEnemy))
	{
		return EQRTeam::Enemy;
	}
	if (const AQRProjectile* OtherProjectile = Cast<AQRProjectile>(Actor))
	{
		return OtherProjectile->GetTeam();
	}
	if (const APawn* Pawn = Cast<APawn>(Actor))
	{
		if (const AController* Controller = Pawn->GetController(); Controller && Controller->IsPlayerController())
		{
			return EQRTeam::Player;
		}
	}
	return EQRTeam::Neutral;
}
