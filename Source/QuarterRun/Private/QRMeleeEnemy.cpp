#include "QRMeleeEnemy.h"

#include "Engine/StaticMesh.h"
#include "TimerManager.h"

AQRMeleeEnemy::AQRMeleeEnemy()
{
	MaxHealth = 40.0f;
	MoveSpeed = 300.0f;
	ExperienceValue = 2;
	SpawnTime = 0.45f;
	AttackCooldown = 1.10f;
	SeparationRadius = 145.0f;
	SetCollisionRadius(54.0f);
	EnemyMeshAsset = TSoftObjectPtr<UStaticMesh>(
		FSoftObjectPath(TEXT("/Game/Meshes/Enemies/SM_Enemy_Crawler.SM_Enemy_Crawler")));
	Tags.Add(TEXT("Enemy.Melee"));
}

void AQRMeleeEnemy::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsDead() || State == EQREnemyState::Spawn)
	{
		return;
	}

	FaceTarget(DeltaSeconds, State == EQREnemyState::Attack ? 3.0f : 9.0f);
	switch (State)
	{
	case EQREnemyState::Seek:
		if (GetTargetDistance2D() <= AttackDistance && GetWorldTimeSeconds() >= NextAttackAllowedTime)
		{
			StartAttackTelegraph();
		}
		else
		{
			MoveWithSteering(GetPlanarDirectionToTarget(), MoveSpeed, DeltaSeconds);
		}
		break;

	case EQREnemyState::Attack:
		MoveWithSteering(LungeDirection, LungeSpeed, DeltaSeconds);
		if (!bDamageAppliedThisLunge && GetTargetDistance2D() <= AttackDistance + 42.0f)
		{
			bDamageAppliedThisLunge = ApplyDamageToTarget(ContactDamage);
		}
		break;

	default:
		break;
	}
}

void AQRMeleeEnemy::InterruptAttackWindup()
{
	if (State != EQREnemyState::Telegraph || IsDead())
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(StateTimer);
	NextAttackAllowedTime = GetWorldTimeSeconds() + AttackCooldown * 0.5f;
	BeginRecovery();
}

void AQRMeleeEnemy::OnSpawnFinished()
{
	Super::OnSpawnFinished();
	NextAttackAllowedTime = GetWorldTimeSeconds() + 0.20f;
}

void AQRMeleeEnemy::StartAttackTelegraph()
{
	if (State != EQREnemyState::Seek || !GetTargetPlayer())
	{
		return;
	}
	LungeDirection = GetPlanarDirectionToTarget();
	NextAttackAllowedTime = GetWorldTimeSeconds() + AttackCooldown;
	BeginTelegraph(TelegraphDuration, LungeDirection);
	GetWorldTimerManager().SetTimer(
		StateTimer,
		this,
		&AQRMeleeEnemy::StartLunge,
		FMath::Max(TelegraphDuration, UE_SMALL_NUMBER),
		false);
}

void AQRMeleeEnemy::StartLunge()
{
	if (IsDead() || State != EQREnemyState::Telegraph)
	{
		return;
	}
	LungeDirection = GetPlanarDirectionToTarget();
	if (LungeDirection.IsNearlyZero())
	{
		LungeDirection = GetActorForwardVector();
	}
	bDamageAppliedThisLunge = false;
	SetEnemyState(EQREnemyState::Attack);
	GetWorldTimerManager().SetTimer(
		StateTimer,
		this,
		&AQRMeleeEnemy::BeginRecovery,
		FMath::Max(LungeDuration, UE_SMALL_NUMBER),
		false);
}

void AQRMeleeEnemy::BeginRecovery()
{
	if (IsDead())
	{
		return;
	}
	SetEnemyState(EQREnemyState::Recover);
	GetWorldTimerManager().SetTimer(
		StateTimer,
		this,
		&AQRMeleeEnemy::FinishRecovery,
		FMath::Max(RecoveryDuration, UE_SMALL_NUMBER),
		false);
}

void AQRMeleeEnemy::FinishRecovery()
{
	if (!IsDead())
	{
		SetEnemyState(EQREnemyState::Seek);
	}
}
