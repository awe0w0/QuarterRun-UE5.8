#include "QREliteEnemy.h"

#include "QRHealthComponent.h"
#include "QRPlayerPawn.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"

AQREliteEnemy::AQREliteEnemy()
{
	MaxHealth = 180.0f;
	MoveSpeed = 190.0f;
	ExperienceValue = 12;
	SpawnTime = 0.55f;
	AttackCooldown = 4.0f;
	SeparationRadius = 190.0f;
	SeparationStrength = 290.0f;
	SetCollisionRadius(72.0f);
	EnemyMeshAsset = TSoftObjectPtr<UStaticMesh>(
		FSoftObjectPath(TEXT("/Game/Meshes/Enemies/SM_Enemy_Bulwark.SM_Enemy_Bulwark")));
	Tags.Add(TEXT("Enemy.Elite"));
}

void AQREliteEnemy::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsDead())
	{
		return;
	}

	// The generated Bulwark mesh stores its rear core in the Col.B emissive
	// mask. A slow pulse keeps the weak point legible from the arena camera.
	const float WeakPointPulse = 0.5f + 0.5f * FMath::Sin(GetWorldTimeSeconds() * 4.0f);
	SetPresentationEmissiveStrength(
		GetDefaultEmissiveStrength() * FMath::Lerp(1.0f, 1.65f, WeakPointPulse));
	if (State == EQREnemyState::Spawn)
	{
		return;
	}

	if (State != EQREnemyState::Attack)
	{
		FaceTarget(DeltaSeconds, 4.5f);
	}
	UpdateDirectionalMitigationFallback();

	if (State == EQREnemyState::Seek)
	{
		if (GetTargetDistance2D() <= ChargeStartDistance && GetWorldTimeSeconds() >= NextChargeAllowedTime)
		{
			StartChargeTelegraph();
		}
		else
		{
			MoveWithSteering(GetPlanarDirectionToTarget(), MoveSpeed, DeltaSeconds);
		}
	}
	else if (State == EQREnemyState::Attack)
	{
		MoveWithSteering(ChargeDirection, ChargeSpeed, DeltaSeconds);
		if (!bDamageAppliedThisCharge && GetTargetDistance2D() <= 182.0f)
		{
			bDamageAppliedThisCharge = ApplyDamageToTarget(ChargeDamage);
		}
	}
}

FQRDamageResult AQREliteEnemy::ReceiveDirectionalDamage(
	const float Damage,
	const FVector SourceLocation,
	AActor* SourceActor,
	const EQRTeam SourceTeam)
{
	bUsingExactDirectionalDamage = true;
	const float PreviousReduction = HealthComponent->GetBaseDamageReduction();
	HealthComponent->SetBaseDamageReduction(0.0f);

	FQRDamageSpec Spec;
	Spec.Damage = IsSourceBehind(SourceLocation) ? Damage * RearDamageMultiplier : Damage;
	Spec.DamageReduction = IsSourceInFront(SourceLocation) ? FrontalDamageReduction : 0.0f;
	Spec.bCanCrit = false;
	Spec.SourceActor = SourceActor;
	Spec.SourceTeam = SourceTeam;
	const FQRDamageResult Result = HealthComponent->ApplyDamage(Spec);

	HealthComponent->SetBaseDamageReduction(PreviousReduction);
	bUsingExactDirectionalDamage = false;
	return Result;
}

void AQREliteEnemy::InterruptAttackWindup()
{
	if (State != EQREnemyState::Telegraph || IsDead())
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(StateTimer);
	NextChargeAllowedTime = GetWorldTimeSeconds() + AttackCooldown * 0.5f;
	BeginRecovery();
}

void AQREliteEnemy::OnSpawnFinished()
{
	Super::OnSpawnFinished();
	NextChargeAllowedTime = GetWorldTimeSeconds() + 0.80f;
	UpdateDirectionalMitigationFallback();
}

void AQREliteEnemy::HandleHealthChanged(const float CurrentHealth, const float InMaxHealth)
{
	const float PreviousHealth = GetLastObservedHealth();
	Super::HandleHealthChanged(CurrentHealth, InMaxHealth);

	AQRPlayerPawn* Player = GetTargetPlayer();
	const float AppliedDamage = FMath::Max(0.0f, PreviousHealth - CurrentHealth);
	if (!bUsingExactDirectionalDamage
		&& !bApplyingRearBonus
		&& AppliedDamage > UE_SMALL_NUMBER
		&& IsValid(Player)
		&& IsSourceBehind(Player->GetActorLocation())
		&& !HealthComponent->IsDead())
	{
		// The shared projectile currently talks directly to Health. This preserves the
		// exposed-core multiplier until callers migrate to ReceiveDirectionalDamage.
		bApplyingRearBonus = true;
		FQRDamageSpec BonusDamage;
		BonusDamage.Damage = AppliedDamage * FMath::Max(0.0f, RearDamageMultiplier - 1.0f);
		BonusDamage.bCanCrit = false;
		BonusDamage.SourceTeam = EQRTeam::Player;
		HealthComponent->ApplyDamage(BonusDamage);
		bApplyingRearBonus = false;
	}
}

void AQREliteEnemy::StartChargeTelegraph()
{
	if (State != EQREnemyState::Seek || !GetTargetPlayer())
	{
		return;
	}
	ChargeDirection = GetPlanarDirectionToTarget();
	NextChargeAllowedTime = GetWorldTimeSeconds() + AttackCooldown;
	BeginTelegraph(ChargeTelegraphDuration, ChargeDirection);
	GetWorldTimerManager().SetTimer(
		StateTimer,
		this,
		&AQREliteEnemy::StartCharge,
		FMath::Max(ChargeTelegraphDuration, UE_SMALL_NUMBER),
		false);
}

void AQREliteEnemy::StartCharge()
{
	if (IsDead() || State != EQREnemyState::Telegraph)
	{
		return;
	}
	ChargeDirection = GetPlanarDirectionToTarget();
	if (ChargeDirection.IsNearlyZero())
	{
		ChargeDirection = GetActorForwardVector();
	}
	bDamageAppliedThisCharge = false;
	SetEnemyState(EQREnemyState::Attack);
	GetWorldTimerManager().SetTimer(
		StateTimer,
		this,
		&AQREliteEnemy::BeginRecovery,
		FMath::Max(ChargeDuration, UE_SMALL_NUMBER),
		false);
}

void AQREliteEnemy::BeginRecovery()
{
	if (IsDead())
	{
		return;
	}
	SetEnemyState(EQREnemyState::Recover);
	GetWorldTimerManager().SetTimer(
		StateTimer,
		this,
		&AQREliteEnemy::FinishRecovery,
		FMath::Max(RecoveryDuration, UE_SMALL_NUMBER),
		false);
}

void AQREliteEnemy::FinishRecovery()
{
	if (!IsDead())
	{
		SetEnemyState(EQREnemyState::Seek);
	}
}

void AQREliteEnemy::UpdateDirectionalMitigationFallback()
{
	const AQRPlayerPawn* Player = GetTargetPlayer();
	const bool bPlayerInFront = IsValid(Player) && IsSourceInFront(Player->GetActorLocation());
	HealthComponent->SetBaseDamageReduction(bPlayerInFront ? FrontalDamageReduction : 0.0f);
}

bool AQREliteEnemy::IsSourceInFront(const FVector& SourceLocation) const
{
	FVector DirectionToSource = SourceLocation - GetActorLocation();
	DirectionToSource.Z = 0.0f;
	return !DirectionToSource.IsNearlyZero()
		&& FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), DirectionToSource.GetSafeNormal()) >= 0.15f;
}

bool AQREliteEnemy::IsSourceBehind(const FVector& SourceLocation) const
{
	FVector DirectionToSource = SourceLocation - GetActorLocation();
	DirectionToSource.Z = 0.0f;
	return !DirectionToSource.IsNearlyZero()
		&& FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), DirectionToSource.GetSafeNormal()) <= -0.15f;
}
