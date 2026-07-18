#include "QRRangedEnemy.h"

#include "QRProjectile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"

AQRRangedEnemy::AQRRangedEnemy()
{
	MaxHealth = 30.0f;
	MoveSpeed = 220.0f;
	ExperienceValue = 3;
	SpawnTime = 0.45f;
	AttackCooldown = 1.80f;
	SeparationRadius = 150.0f;
	SetCollisionRadius(48.0f);
	ProjectileClass = AQRProjectile::StaticClass();
	EnemyMeshAsset = TSoftObjectPtr<UStaticMesh>(
		FSoftObjectPath(TEXT("/Game/Meshes/Enemies/SM_Enemy_Spitter.SM_Enemy_Spitter")));
	Tags.Add(TEXT("Enemy.Ranged"));
}

void AQRRangedEnemy::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsDead() || State == EQREnemyState::Spawn)
	{
		return;
	}

	FaceTarget(DeltaSeconds, 7.0f);
	if (State != EQREnemyState::Seek)
	{
		return;
	}

	const float Distance = GetTargetDistance2D();
	const FVector ToTarget = GetPlanarDirectionToTarget();
	if (Distance > ApproachDistance)
	{
		MoveWithSteering(ToTarget, MoveSpeed, DeltaSeconds);
	}
	else if (Distance < RetreatDistance)
	{
		MoveWithSteering(-ToTarget, MoveSpeed, DeltaSeconds);
	}
	else
	{
		const FVector StrafeDirection = FVector::CrossProduct(FVector::UpVector, ToTarget) * StrafeSign;
		const float DistanceCorrection = FMath::Clamp((Distance - IdealDistance) / 200.0f, -0.35f, 0.35f);
		MoveWithSteering(StrafeDirection + ToTarget * DistanceCorrection, MoveSpeed, DeltaSeconds);
	}

	if (Distance <= MaximumFireDistance && GetWorldTimeSeconds() >= NextShotAllowedTime)
	{
		StartShotTelegraph();
	}
}

void AQRRangedEnemy::InterruptAttackWindup()
{
	if (State != EQREnemyState::Telegraph || IsDead())
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(StateTimer);
	NextShotAllowedTime = GetWorldTimeSeconds() + AttackCooldown * 0.5f;
	BeginRecovery();
}

void AQRRangedEnemy::OnSpawnFinished()
{
	Super::OnSpawnFinished();
	StrafeSign = (GetUniqueID() & 1) == 0 ? 1.0f : -1.0f;
	NextShotAllowedTime = GetWorldTimeSeconds() + 0.35f;
}

void AQRRangedEnemy::StartShotTelegraph()
{
	if (State != EQREnemyState::Seek || !GetTargetPlayer())
	{
		return;
	}
	TelegraphDirection = GetPlanarDirectionToTarget();
	NextShotAllowedTime = GetWorldTimeSeconds() + AttackCooldown;
	// Col.B masks the generated muzzle geometry, so this primarily brightens
	// the cannon opening during its readable firing tell.
	SetPresentationEmissiveStrength(FMath::Max(11.0f, GetDefaultEmissiveStrength() * 2.4f));
	BeginTelegraph(TelegraphDuration, TelegraphDirection);
	GetWorldTimerManager().SetTimer(
		StateTimer,
		this,
		&AQRRangedEnemy::FireProjectile,
		FMath::Max(TelegraphDuration, UE_SMALL_NUMBER),
		false);
}

void AQRRangedEnemy::FireProjectile()
{
	if (IsDead() || State != EQREnemyState::Telegraph || !GetWorld())
	{
		return;
	}

	FVector FireDirection = GetPlanarDirectionToTarget();
	if (FireDirection.IsNearlyZero())
	{
		FireDirection = TelegraphDirection.IsNearlyZero() ? GetActorForwardVector() : TelegraphDirection;
	}
	const FVector SpawnLocation = GetActorLocation() + FireDirection * 72.0f + FVector(0.0f, 0.0f, 42.0f);

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	TSubclassOf<AQRProjectile> ClassToSpawn = ProjectileClass;
	if (!ClassToSpawn)
	{
		ClassToSpawn = AQRProjectile::StaticClass();
	}
	AQRProjectile* Projectile = GetWorld()->SpawnActor<AQRProjectile>(
		ClassToSpawn,
		SpawnLocation,
		FireDirection.Rotation(),
		SpawnParameters);
	if (Projectile)
	{
		// Kept in one adapter point so changes to the shared projectile API remain local.
		Projectile->InitializeProjectile(
			EQRTeam::Enemy,
			ProjectileDamage,
			0,
			false,
			0,
			0.0f,
			1.0f,
			1.45f,
			4.0f);
		Projectile->Launch(FireDirection, ProjectileSpeed);
	}

	SetEnemyState(EQREnemyState::Attack);
	BeginRecovery();
}

void AQRRangedEnemy::BeginRecovery()
{
	SetPresentationEmissiveStrength(GetDefaultEmissiveStrength());
	if (IsDead())
	{
		return;
	}
	SetEnemyState(EQREnemyState::Recover);
	GetWorldTimerManager().SetTimer(
		StateTimer,
		this,
		&AQRRangedEnemy::FinishRecovery,
		FMath::Max(RecoveryDuration, UE_SMALL_NUMBER),
		false);
}

void AQRRangedEnemy::FinishRecovery()
{
	if (!IsDead())
	{
		StrafeSign *= -1.0f;
		SetEnemyState(EQREnemyState::Seek);
	}
}
