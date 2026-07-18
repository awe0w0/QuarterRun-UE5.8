#include "QRBossSentinel.h"

#include "QRAudioSubsystem.h"
#include "QRBGMDirector.h"
#include "QRCombatFeedbackSubsystem.h"
#include "QRGameInstance.h"
#include "QRGameMode.h"
#include "QRHUD.h"
#include "QRHealthComponent.h"
#include "QREnemyBase.h"
#include "QRMeleeEnemy.h"
#include "QRProjectile.h"
#include "QRRangedEnemy.h"
#include "QRWarningDecalActor.h"
#include "QRWaveDirector.h"
#include "QuarterRun.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "TimerManager.h"

namespace QRBossConstants
{
	constexpr float PhaseTwoThreshold = 0.70f;
	constexpr float PhaseThreeThreshold = 0.35f;
	constexpr float CoreSlamWarningSeconds = 1.0f;
	constexpr float CoreSlamRadius = 500.0f;
	constexpr float SweepWarningSeconds = 1.2f;
	constexpr float MineWarningSeconds = 1.4f;
	constexpr float SweepRange = 1200.0f;
	constexpr float SweepHalfWidth = 90.0f;
	constexpr int32 SweepSteps = 31;
	constexpr float SweepStepSeconds = 0.04f;
	constexpr float SweepDegrees = 150.0f;
	const FName TeamEnemy(TEXT("Team.Enemy"));
	const FText BossDisplayName = NSLOCTEXT("QuarterRun", "FoundrySentinelName", "Foundry Sentinel");
}

AQRBossSentinel::AQRBossSentinel()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(SceneRoot);

	auto MakeVisualPart = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetupAttachment(SceneRoot);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
		return Component;
	};

	BaseMesh = MakeVisualPart(TEXT("BaseMesh"));
	ArmsMesh = MakeVisualPart(TEXT("ArmsMesh"));
	CoreMesh = MakeVisualPart(TEXT("CoreMesh"));

	DamageCollision = CreateDefaultSubobject<USphereComponent>(TEXT("DamageCollision"));
	DamageCollision->SetupAttachment(SceneRoot);
	DamageCollision->InitSphereRadius(250.0f);
	DamageCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	DamageCollision->SetCollisionObjectType(ECC_WorldDynamic);
	DamageCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
	DamageCollision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	DamageCollision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	DamageCollision->SetGenerateOverlapEvents(true);

	Health = CreateDefaultSubobject<UQRHealthComponent>(TEXT("Health"));
	ProjectileClass = AQRProjectile::StaticClass();
	MeleeEnemyClass = AQRMeleeEnemy::StaticClass();
	RangedEnemyClass = AQRRangedEnemy::StaticClass();

	BaseMeshAsset = TSoftObjectPtr<UStaticMesh>(
		FSoftObjectPath(TEXT("/Game/Meshes/Boss/SM_Boss_Base.SM_Boss_Base")));
	ArmsMeshAsset = TSoftObjectPtr<UStaticMesh>(
		FSoftObjectPath(TEXT("/Game/Meshes/Boss/SM_Boss_Arms.SM_Boss_Arms")));
	CoreMeshAsset = TSoftObjectPtr<UStaticMesh>(
		FSoftObjectPath(TEXT("/Game/Meshes/Boss/SM_Boss_Core.SM_Boss_Core")));

	Tags.AddUnique(QRBossConstants::TeamEnemy);
}

void AQRBossSentinel::BeginPlay()
{
	Super::BeginPlay();

	ResolveVisualAssets();
	ResolveEnemyClasses();

	Health->OnHealthChanged.AddUObject(this, &AQRBossSentinel::HandleHealthChanged);
	Health->OnDeath.AddUObject(this, &AQRBossSentinel::HandleBossDeath);
	Health->Initialize(MaximumHealth);

	int32 Seed = GetUniqueID();
	if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
	{
		bSmokeMode = GameInstance->IsSmokeTest();
		if (bSmokeMode)
		{
			Seed = GameInstance->GetSmokeSeed();
		}
	}
	AttackRandom.Initialize(Seed);

	if (bAutoActivateOnBeginPlay)
	{
		ActivateBoss();
	}
}

void AQRBossSentinel::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindFromPlayerDeath();
	if (Health)
	{
		Health->OnHealthChanged.RemoveAll(this);
		Health->OnDeath.RemoveAll(this);
	}
	if (GetWorld())
	{
		GetWorldTimerManager().ClearAllTimersForObject(this);
	}
	DestroyActiveWarnings();
	Super::EndPlay(EndPlayReason);
}

void AQRBossSentinel::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bCombatActive || bVictorySequenceStarted)
	{
		return;
	}

	PresentationTime += DeltaSeconds;
	if (!bSweepDamageActive && ArmsMesh)
	{
		ArmsMesh->AddLocalRotation(FRotator(0.0f, ArmsRotationSpeed * DeltaSeconds, 0.0f));
	}
	if (CoreMesh)
	{
		const float Bob = FMath::Sin(PresentationTime * 2.2f) * 12.0f;
		const float Pulse = 1.0f + FMath::Sin(PresentationTime * 3.1f) * 0.035f;
		CoreMesh->SetRelativeLocation(FVector(0.0f, 0.0f, Bob));
		CoreMesh->SetRelativeScale3D(FVector(Pulse));
	}
	if (CurrentPhase == EQRBossPhase::Phase3)
	{
		const float PillarPulse = 3.0f + (FMath::Sin(PresentationTime * 4.0f) * 0.5f + 0.5f) * 4.0f;
		for (UMaterialInstanceDynamic* Material : PillarPulseMaterials)
		{
			if (Material)
			{
				Material->SetScalarParameterValue(TEXT("EmissiveStrength"), PillarPulse);
			}
		}
	}
}

EQRBossPhase AQRBossSentinel::ResolvePhaseForHealthRatio(
	const float HealthRatio,
	const EQRBossPhase CurrentPhase)
{
	if (CurrentPhase == EQRBossPhase::Dead)
	{
		return EQRBossPhase::Dead;
	}

	const float Ratio = FMath::IsFinite(HealthRatio) ? FMath::Clamp(HealthRatio, 0.0f, 1.0f) : 1.0f;
	EQRBossPhase DesiredPhase = EQRBossPhase::Phase1;
	if (Ratio <= 0.0f)
	{
		DesiredPhase = EQRBossPhase::Dead;
	}
	else if (Ratio < QRBossConstants::PhaseThreeThreshold)
	{
		DesiredPhase = EQRBossPhase::Phase3;
	}
	else if (Ratio < QRBossConstants::PhaseTwoThreshold)
	{
		DesiredPhase = EQRBossPhase::Phase2;
	}

	return static_cast<uint8>(DesiredPhase) < static_cast<uint8>(CurrentPhase)
		? CurrentPhase
		: DesiredPhase;
}

void AQRBossSentinel::ActivateBoss()
{
	if (bCombatActive || bVictorySequenceStarted || !Health || Health->IsDead())
	{
		return;
	}

	bCombatActive = true;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	DamageCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BindToPlayerDeath();
	UpdateBossHUD(Health->GetHealth(), Health->GetMaxHealth(), true);
	EnterPhase(1);
}

void AQRBossSentinel::StopForPlayerDefeat()
{
	if (bVictorySequenceStarted || !bCombatActive)
	{
		return;
	}

	bCombatActive = false;
	bAttackInProgress = false;
	bInPhaseTransition = false;
	if (Health)
	{
		Health->SetInvulnerable(true);
	}
	GetWorldTimerManager().ClearAllTimersForObject(this);
	DestroyActiveWarnings();
	DestroyEnemyProjectiles(false);
	UE_LOG(LogQuarterRun, Display, TEXT("Foundry Sentinel stopped after player defeat."));
}

bool AQRBossSentinel::CanAttack() const
{
	return bCombatActive
		&& !bVictorySequenceStarted
		&& !bInPhaseTransition
		&& Health
		&& !Health->IsDead();
}

bool AQRBossSentinel::BeginAttack(const int32 Parts)
{
	if (!CanAttack() || bAttackInProgress)
	{
		return false;
	}
	bAttackInProgress = true;
	PendingAttackParts = FMath::Max(1, Parts);
	return true;
}

void AQRBossSentinel::CompleteAttackPart()
{
	if (!bAttackInProgress)
	{
		return;
	}
	--PendingAttackParts;
	if (PendingAttackParts <= 0)
	{
		FinishAttack();
	}
}

void AQRBossSentinel::ScheduleNextAttack(const float OverrideDelay)
{
	if (!CanAttack() || bAttackInProgress)
	{
		return;
	}

	float Delay = OverrideDelay >= 0.0f ? OverrideDelay : AttackRandom.FRandRange(2.2f, 3.0f);
	if (CurrentPhase == EQRBossPhase::Phase3 && OverrideDelay < 0.0f)
	{
		Delay *= 0.75f;
	}
	GetWorldTimerManager().SetTimer(
		AttackTimerHandle,
		this,
		&AQRBossSentinel::StartNextAttack,
		FMath::Max(0.01f, Delay),
		false);
}

void AQRBossSentinel::StartNextAttack()
{
	if (!CanAttack() || bAttackInProgress)
	{
		return;
	}
	BindToPlayerDeath();

	int32 AttackIndex = 0;
	if (bSmokeMode)
	{
		// Deterministic smoke coverage still executes a complete timed attack in every phase.
		AttackIndex = CurrentPhase == EQRBossPhase::Phase1
			? 0
			: (CurrentPhase == EQRBossPhase::Phase2 ? 3 : 5);
	}
	else if (CurrentPhase == EQRBossPhase::Phase1)
	{
		AttackIndex = AttackRandom.RandRange(0, 2);
	}
	else if (CurrentPhase == EQRBossPhase::Phase2)
	{
		AttackIndex = AttackRandom.RandRange(0, 4);
	}
	else
	{
		// Phase 3 adds two combinations while retaining the original attacks.
		AttackIndex = AttackRandom.RandRange(2, 6);
	}

	if (!bSmokeMode && AttackIndex == LastAttackIndex)
	{
		AttackIndex = CurrentPhase == EQRBossPhase::Phase1
			? (AttackIndex + 1) % 3
			: (CurrentPhase == EQRBossPhase::Phase2 ? (AttackIndex + 1) % 5 : 2 + ((AttackIndex - 1) % 5));
	}
	LastAttackIndex = AttackIndex;

	switch (AttackIndex)
	{
	case 0:
		StartRadialShards();
		break;
	case 1:
		StartCoreSlam();
		break;
	case 2:
		StartTrackingVolley();
		break;
	case 3:
		StartSweepBeam();
		break;
	case 4:
		StartShardMines();
		break;
	case 5:
		StartPhaseThreeRadialMines();
		break;
	case 6:
	default:
		StartPhaseThreeSweepSlam();
		break;
	}
}

void AQRBossSentinel::StartRadialShards()
{
	if (!BeginAttack())
	{
		return;
	}
	FireRadialWave(0.0f);
	GetWorldTimerManager().SetTimer(
		AttackStepTimerHandle,
		this,
		&AQRBossSentinel::FireReverseRadialWave,
		1.8f,
		false);
}

void AQRBossSentinel::FireRadialWave(const float AngleOffsetDegrees)
{
	const FVector Origin = CoreMesh ? CoreMesh->GetComponentLocation() : GetActorLocation() + FVector(0.0f, 0.0f, 180.0f);
	for (int32 Index = 0; Index < 12; ++Index)
	{
		const float Angle = AngleOffsetDegrees + (360.0f / 12.0f) * static_cast<float>(Index);
		const FVector Direction = FRotator(0.0f, Angle, 0.0f).Vector();
		SpawnEnemyProjectile(Origin + Direction * 120.0f, Direction, 12.0f, 900.0f, 5.0f);
	}
	PlayBossSFX(TEXT("Enemy_Shot"), Origin, 0.8f);
}

void AQRBossSentinel::FireReverseRadialWave()
{
	if (!CanAttack() || !bAttackInProgress)
	{
		return;
	}
	// Half-step offset makes the second, reverse-ordered ring visibly distinct.
	FireRadialWave(15.0f);
	CompleteAttackPart();
}

void AQRBossSentinel::StartCoreSlam()
{
	if (!BeginAttack())
	{
		return;
	}
	bSweepThenSlamCombo = false;
	StartCoreSlamTelegraph();
}

void AQRBossSentinel::StartCoreSlamTelegraph()
{
	const FVector WarningLocation = ProjectToArenaFloor(GetActorLocation());
	SpawnWarning(WarningLocation, QRBossConstants::CoreSlamRadius, QRBossConstants::CoreSlamWarningSeconds);
	PlayBossSFX(TEXT("Boss_Telegraph"), WarningLocation);
	GetWorldTimerManager().SetTimer(
		AttackStepTimerHandle,
		this,
		&AQRBossSentinel::ResolveCoreSlam,
		QRBossConstants::CoreSlamWarningSeconds,
		false);
}

void AQRBossSentinel::ResolveCoreSlam()
{
	if (!CanAttack() || !bAttackInProgress)
	{
		return;
	}
	const FVector Epicentre = GetActorLocation();
	if (AActor* Player = GetPlayerActor(); Player
		&& FVector::DistSquared2D(Player->GetActorLocation(), Epicentre)
			<= FMath::Square(QRBossConstants::CoreSlamRadius))
	{
		ApplyDamageToActor(Player, 24.0f);
	}
	PlayBossSFX(TEXT("Explosion"), Epicentre);
	if (UQRCombatFeedbackSubsystem* Feedback = GetWorld()->GetSubsystem<UQRCombatFeedbackSubsystem>())
	{
		Feedback->SpawnBurst(Epicentre + FVector(0.0f, 0.0f, 30.0f), EQRTeam::Enemy, 10);
	}
	CompleteAttackPart();
}

void AQRBossSentinel::StartTrackingVolley()
{
	if (!BeginAttack())
	{
		return;
	}
	TrackingBurstsRemaining = 3;
	FireTrackingVolleyBurst();
}

void AQRBossSentinel::FireTrackingVolleyBurst()
{
	if (!CanAttack() || !bAttackInProgress)
	{
		return;
	}

	const FVector Origin = CoreMesh ? CoreMesh->GetComponentLocation() : GetActorLocation() + FVector(0.0f, 0.0f, 180.0f);
	FVector AimDirection = (GetPredictedPlayerLocation(0.35f) - Origin).GetSafeNormal2D();
	if (AimDirection.IsNearlyZero())
	{
		AimDirection = GetActorForwardVector().GetSafeNormal2D();
	}
	for (const float Spread : {-8.0f, 0.0f, 8.0f})
	{
		const FVector Direction = AimDirection.RotateAngleAxis(Spread, FVector::UpVector);
		SpawnEnemyProjectile(Origin + Direction * 110.0f, Direction, 10.0f, 1100.0f, 4.0f);
	}
	PlayBossSFX(TEXT("Enemy_Shot"), Origin, 0.75f);

	--TrackingBurstsRemaining;
	if (TrackingBurstsRemaining > 0)
	{
		GetWorldTimerManager().SetTimer(
			AttackStepTimerHandle,
			this,
			&AQRBossSentinel::FireTrackingVolleyBurst,
			0.32f,
			false);
	}
	else
	{
		CompleteAttackPart();
	}
}

void AQRBossSentinel::StartSweepBeam()
{
	if (!BeginAttack())
	{
		return;
	}
	bSweepThenSlamCombo = false;
	StartSweepTelegraph();
}

void AQRBossSentinel::StartSweepTelegraph()
{
	FVector AimDirection = (GetPredictedPlayerLocation(0.2f) - GetActorLocation()).GetSafeNormal2D();
	if (AimDirection.IsNearlyZero())
	{
		AimDirection = GetActorForwardVector().GetSafeNormal2D();
	}
	SweepStartYaw = AimDirection.Rotation().Yaw - QRBossConstants::SweepDegrees * 0.5f;
	const FVector StartDirection = FRotator(0.0f, SweepStartYaw, 0.0f).Vector();
	SpawnSweepLineWarnings(StartDirection);
	PlayBossSFX(TEXT("Boss_Telegraph"), GetActorLocation());
	GetWorldTimerManager().SetTimer(
		AttackStepTimerHandle,
		this,
		&AQRBossSentinel::BeginSweepDamage,
		QRBossConstants::SweepWarningSeconds,
		false);
}

void AQRBossSentinel::BeginSweepDamage()
{
	if (!CanAttack() || !bAttackInProgress)
	{
		return;
	}
	SweepHitActors.Reset();
	SweepStepIndex = 0;
	bSweepDamageActive = true;
	GetWorldTimerManager().SetTimer(
		AttackStepTimerHandle,
		this,
		&AQRBossSentinel::AdvanceSweepDamage,
		QRBossConstants::SweepStepSeconds,
		true,
		0.0f);
}

void AQRBossSentinel::AdvanceSweepDamage()
{
	if (!CanAttack() || !bAttackInProgress)
	{
		GetWorldTimerManager().ClearTimer(AttackStepTimerHandle);
		bSweepDamageActive = false;
		return;
	}

	const float Alpha = static_cast<float>(SweepStepIndex) / static_cast<float>(QRBossConstants::SweepSteps - 1);
	const float BeamYaw = SweepStartYaw + QRBossConstants::SweepDegrees * Alpha;
	const FVector BeamDirection = FRotator(0.0f, BeamYaw, 0.0f).Vector().GetSafeNormal2D();
	if (ArmsMesh)
	{
		ArmsMesh->SetWorldRotation(FRotator(0.0f, BeamYaw, 0.0f));
	}

	if (AActor* Player = GetPlayerActor())
	{
		const TWeakObjectPtr<AActor> WeakPlayer(Player);
		if (!SweepHitActors.Contains(WeakPlayer))
		{
			const FVector ToPlayer = Player->GetActorLocation() - GetActorLocation();
			const float AlongBeam = FVector::DotProduct(ToPlayer.GetSafeNormal2D(), BeamDirection) * ToPlayer.Size2D();
			const float LateralDistance = FMath::Abs(ToPlayer.X * BeamDirection.Y - ToPlayer.Y * BeamDirection.X);
			if (AlongBeam >= 0.0f && AlongBeam <= QRBossConstants::SweepRange
				&& LateralDistance <= QRBossConstants::SweepHalfWidth)
			{
				SweepHitActors.Add(WeakPlayer);
				ApplyDamageToActor(Player, 20.0f);
			}
		}
	}

	++SweepStepIndex;
	if (SweepStepIndex >= QRBossConstants::SweepSteps)
	{
		GetWorldTimerManager().ClearTimer(AttackStepTimerHandle);
		bSweepDamageActive = false;
		if (bSweepThenSlamCombo)
		{
			bSweepThenSlamCombo = false;
			StartCoreSlamTelegraph();
		}
		else
		{
			CompleteAttackPart();
		}
	}
}

void AQRBossSentinel::StartShardMines()
{
	if (!BeginAttack())
	{
		return;
	}
	SpawnShardMineWarnings();
}

void AQRBossSentinel::SpawnShardMineWarnings()
{
	PendingMineLocations.Reset();
	const FVector Centre = GetPredictedPlayerLocation(0.15f);
	const float StartAngle = AttackRandom.FRandRange(0.0f, 360.0f);
	for (int32 Index = 0; Index < 5; ++Index)
	{
		const float Angle = StartAngle + 72.0f * static_cast<float>(Index);
		const float Radius = Index == 0 ? 0.0f : AttackRandom.FRandRange(190.0f, 390.0f);
		const FVector Offset = FRotator(0.0f, Angle, 0.0f).Vector() * Radius;
		const FVector MineLocation = ProjectToArenaFloor(Centre + Offset);
		PendingMineLocations.Add(MineLocation);
		SpawnWarning(MineLocation, 180.0f, QRBossConstants::MineWarningSeconds);
	}
	PlayBossSFX(TEXT("Boss_Telegraph"), Centre);
	GetWorldTimerManager().SetTimer(
		SecondaryStepTimerHandle,
		this,
		&AQRBossSentinel::ResolveShardMines,
		QRBossConstants::MineWarningSeconds,
		false);
}

void AQRBossSentinel::ResolveShardMines()
{
	if (!CanAttack() || !bAttackInProgress)
	{
		PendingMineLocations.Reset();
		return;
	}

	AActor* Player = GetPlayerActor();
	for (const FVector& MineLocation : PendingMineLocations)
	{
		if (Player && FVector::DistSquared2D(Player->GetActorLocation(), MineLocation) <= FMath::Square(180.0f))
		{
			ApplyDamageToActor(Player, 16.0f);
		}
		PlayBossSFX(TEXT("Explosion"), MineLocation, 0.75f);
		if (UQRCombatFeedbackSubsystem* Feedback = GetWorld()->GetSubsystem<UQRCombatFeedbackSubsystem>())
		{
			Feedback->SpawnBurst(MineLocation + FVector(0.0f, 0.0f, 18.0f), EQRTeam::Enemy, 6);
		}
	}
	PendingMineLocations.Reset();
	CompleteAttackPart();
}

void AQRBossSentinel::StartPhaseThreeRadialMines()
{
	if (!BeginAttack(2))
	{
		return;
	}
	FireRadialWave(0.0f);
	GetWorldTimerManager().SetTimer(
		AttackStepTimerHandle,
		this,
		&AQRBossSentinel::FireComboReverseRadial,
		1.8f,
		false);
	GetWorldTimerManager().SetTimer(
		SecondaryStepTimerHandle,
		this,
		&AQRBossSentinel::StartComboMineTelegraph,
		0.35f,
		false);
}

void AQRBossSentinel::StartComboMineTelegraph()
{
	if (!CanAttack() || !bAttackInProgress)
	{
		return;
	}
	PendingMineLocations.Reset();
	const FVector Centre = GetPredictedPlayerLocation(0.15f);
	const float StartAngle = AttackRandom.FRandRange(0.0f, 360.0f);
	for (int32 Index = 0; Index < 5; ++Index)
	{
		const float Radius = Index == 0 ? 0.0f : AttackRandom.FRandRange(190.0f, 390.0f);
		const FVector Offset = FRotator(0.0f, StartAngle + Index * 72.0f, 0.0f).Vector() * Radius;
		const FVector MineLocation = ProjectToArenaFloor(Centre + Offset);
		PendingMineLocations.Add(MineLocation);
		SpawnWarning(MineLocation, 180.0f, QRBossConstants::MineWarningSeconds);
	}
	PlayBossSFX(TEXT("Boss_Telegraph"), Centre);
	GetWorldTimerManager().SetTimer(
		SecondaryStepTimerHandle,
		this,
		&AQRBossSentinel::ResolveComboMines,
		QRBossConstants::MineWarningSeconds,
		false);
}

void AQRBossSentinel::FireComboReverseRadial()
{
	if (!CanAttack() || !bAttackInProgress)
	{
		return;
	}
	FireRadialWave(15.0f);
	CompleteAttackPart();
}

void AQRBossSentinel::ResolveComboMines()
{
	ResolveShardMines();
}

void AQRBossSentinel::StartPhaseThreeSweepSlam()
{
	if (!BeginAttack())
	{
		return;
	}
	bSweepThenSlamCombo = true;
	StartSweepTelegraph();
}

void AQRBossSentinel::FinishAttack()
{
	if (!bAttackInProgress)
	{
		return;
	}

	bAttackInProgress = false;
	bSweepDamageActive = false;
	bSweepThenSlamCombo = false;
	PendingAttackParts = 0;
	++AttacksCompletedThisPhase;

	if (!CanAttack())
	{
		return;
	}
	if (bSmokeMode && AttacksCompletedThisPhase == 1 && Health)
	{
		// Smoke damage is real player damage. Each phase protects itself until
		// one complete attack has executed, preserving the fairness coverage.
		Health->SetInvulnerable(false);
	}
	ScheduleNextAttack(bSmokeMode ? 0.20f : -1.0f);
}

void AQRBossSentinel::CancelAttackState()
{
	GetWorldTimerManager().ClearTimer(AttackTimerHandle);
	GetWorldTimerManager().ClearTimer(AttackStepTimerHandle);
	GetWorldTimerManager().ClearTimer(SecondaryStepTimerHandle);
	bAttackInProgress = false;
	bSweepDamageActive = false;
	bSweepThenSlamCombo = false;
	PendingAttackParts = 0;
	TrackingBurstsRemaining = 0;
	PendingMineLocations.Reset();
	DestroyActiveWarnings();
}

void AQRBossSentinel::EvaluateHealthAndAdvancePhase()
{
	if (!bCombatActive || bVictorySequenceStarted || !Health || Health->IsDead())
	{
		return;
	}
	const EQRBossPhase Desired = ResolvePhaseForHealthRatio(Health->GetHealthPercent(), CurrentPhase);
	if (Desired != EQRBossPhase::Dead && static_cast<uint8>(Desired) > static_cast<uint8>(CurrentPhase))
	{
		// Runtime transitions advance one step at a time even when a large hit crosses both thresholds.
		EnterPhase(static_cast<int32>(CurrentPhase) + 1);
	}
}

void AQRBossSentinel::EnterPhase(int32 NewPhase)
{
	if (!bCombatActive || bVictorySequenceStarted)
	{
		return;
	}
	NewPhase = FMath::Clamp(NewPhase, 1, 3);
	if (EnteredPhases.IsEmpty())
	{
		NewPhase = 1;
	}
	else
	{
		NewPhase = FMath::Min(NewPhase, static_cast<int32>(CurrentPhase) + 1);
	}
	if (EnteredPhases.Contains(NewPhase) || NewPhase < static_cast<int32>(CurrentPhase))
	{
		return;
	}

	CancelAttackState();
	CurrentPhase = static_cast<EQRBossPhase>(NewPhase);
	EnteredPhases.Add(NewPhase);
	AttacksCompletedThisPhase = 0;
	LastAttackIndex = INDEX_NONE;

	ApplyPhasePresentation();
	OnPhaseChanged.Broadcast(NewPhase);
	NotifyBossMusic(NewPhase);
	if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
	{
		GameInstance->MarkBossPhaseSeen(NewPhase);
	}
	UpdateBossHUD(Health->GetHealth(), Health->GetMaxHealth(), true);
	UE_LOG(LogQuarterRun, Display, TEXT("Foundry Sentinel entered Phase %d at %.1f / %.1f health."),
		NewPhase, Health->GetHealth(), Health->GetMaxHealth());

	if (NewPhase == 1)
	{
		if (bSmokeMode)
		{
			Health->SetInvulnerable(true);
		}
		ScheduleNextAttack(bSmokeMode ? 0.20f : -1.0f);
		return;
	}

	bInPhaseTransition = true;
	Health->SetInvulnerable(true);
	DestroyEnemyProjectiles(true);
	PlayBossSFX(TEXT("Boss_Telegraph"), GetActorLocation(), 1.0f);

	if (NewPhase == 2)
	{
		SummonPhaseTwoMinions();
	}
	else
	{
		GetWorldTimerManager().SetTimer(
			PhaseThreeSummonTimerHandle,
			this,
			&AQRBossSentinel::SummonPhaseThreeReinforcements,
			12.0f,
			true,
			12.0f);
	}

	GetWorldTimerManager().SetTimer(
		TransitionTimerHandle,
		this,
		&AQRBossSentinel::EndPhaseTransition,
		PhaseTransitionInvulnerability,
		false);
}

void AQRBossSentinel::EndPhaseTransition()
{
	if (!bCombatActive || bVictorySequenceStarted || !Health || Health->IsDead())
	{
		return;
	}
	bInPhaseTransition = false;
	Health->SetInvulnerable(bSmokeMode);
	EvaluateHealthAndAdvancePhase();
	if (!bInPhaseTransition && CanAttack())
	{
		ScheduleNextAttack(bSmokeMode ? 0.20f : -1.0f);
	}
}

AQRProjectile* AQRBossSentinel::SpawnEnemyProjectile(
	const FVector& Location,
	const FVector& Direction,
	const float Damage,
	const float Speed,
	const float Lifetime)
{
	if (!CanAttack() || !ProjectileClass || !GetWorld())
	{
		return nullptr;
	}
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AQRProjectile* Projectile = GetWorld()->SpawnActor<AQRProjectile>(
		ProjectileClass,
		Location,
		Direction.Rotation(),
		SpawnParameters);
	if (Projectile)
	{
		Projectile->InitializeProjectile(EQRTeam::Enemy, Damage, 0, false, 0, 0.0f, 1.0f, 1.15f, Lifetime);
		Projectile->Launch(Direction, Speed);
		SpawnedProjectiles.Add(Projectile);
	}
	return Projectile;
}

AQRWarningDecalActor* AQRBossSentinel::SpawnWarning(
	const FVector& Location,
	const float Radius,
	const float Duration)
{
	if (!GetWorld() || bVictorySequenceStarted)
	{
		return nullptr;
	}
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AQRWarningDecalActor* Warning = GetWorld()->SpawnActor<AQRWarningDecalActor>(
		AQRWarningDecalActor::StaticClass(),
		Location,
		FRotator::ZeroRotator,
		SpawnParameters);
	if (Warning)
	{
		Warning->InitializeWarning(Radius, Duration);
		ActiveWarnings.Add(Warning);
	}
	return Warning;
}

void AQRBossSentinel::SpawnSweepLineWarnings(const FVector& Direction)
{
	const FVector FlatDirection = Direction.GetSafeNormal2D();
	for (int32 Index = 1; Index <= 7; ++Index)
	{
		const float Distance = QRBossConstants::SweepRange * static_cast<float>(Index) / 7.0f;
		SpawnWarning(ProjectToArenaFloor(GetActorLocation() + FlatDirection * Distance), 48.0f,
			QRBossConstants::SweepWarningSeconds);
	}
}

void AQRBossSentinel::ApplyDamageToActor(AActor* Target, const float Damage) const
{
	if (!IsValid(Target) || Damage <= 0.0f)
	{
		return;
	}
	if (UQRHealthComponent* TargetHealth = Target->FindComponentByClass<UQRHealthComponent>())
	{
		FQRDamageSpec DamageSpec;
		DamageSpec.Damage = Damage;
		DamageSpec.bCanCrit = false;
		DamageSpec.SourceTeam = EQRTeam::Enemy;
		DamageSpec.SourceActor = const_cast<AQRBossSentinel*>(this);
		TargetHealth->ApplyDamage(DamageSpec);
	}
}

AActor* AQRBossSentinel::GetPlayerActor() const
{
	return UGameplayStatics::GetPlayerPawn(this, 0);
}

FVector AQRBossSentinel::GetPredictedPlayerLocation(const float PredictionSeconds) const
{
	if (AActor* Player = GetPlayerActor())
	{
		return Player->GetActorLocation() + Player->GetVelocity() * FMath::Max(0.0f, PredictionSeconds);
	}
	return GetActorLocation() + GetActorForwardVector() * 650.0f;
}

FVector AQRBossSentinel::ProjectToArenaFloor(const FVector& Location) const
{
	if (GetWorld())
	{
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(QRBossArenaFloor), false, this);
		if (GetWorld()->LineTraceSingleByChannel(
			Hit,
			Location + FVector(0.0f, 0.0f, 500.0f),
			Location - FVector(0.0f, 0.0f, 2000.0f),
			ECC_Visibility,
			Params))
		{
			return Hit.ImpactPoint + FVector(0.0f, 0.0f, 3.0f);
		}
	}
	FVector Fallback = Location;
	Fallback.Z = GetActorLocation().Z - 117.0f;
	return Fallback;
}

void AQRBossSentinel::ResolveVisualAssets()
{
	auto ResolveMesh = [](const TSoftObjectPtr<UStaticMesh>& Asset, UStaticMeshComponent* Component)
	{
		if (!Component || Asset.IsNull())
		{
			return;
		}
		const FSoftObjectPath Path = Asset.ToSoftObjectPath();
		if (FPackageName::DoesPackageExist(Path.GetLongPackageName()))
		{
			Component->SetStaticMesh(Asset.LoadSynchronous());
		}
	};
	ResolveMesh(BaseMeshAsset, BaseMesh);
	ResolveMesh(ArmsMeshAsset, ArmsMesh);
	ResolveMesh(CoreMeshAsset, CoreMesh);

	if (CoreMesh && CoreMesh->GetMaterial(0))
	{
		CoreMaterial = CoreMesh->CreateAndSetMaterialInstanceDynamic(0);
	}
	ApplyPhasePresentation();
}

void AQRBossSentinel::ApplyPhasePresentation()
{
	switch (CurrentPhase)
	{
	case EQRBossPhase::Phase1:
		ArmsRotationSpeed = 35.0f;
		if (CoreMaterial) CoreMaterial->SetScalarParameterValue(TEXT("EmissiveStrength"), 3.0f);
		break;
	case EQRBossPhase::Phase2:
		ArmsRotationSpeed = 70.0f;
		if (CoreMaterial) CoreMaterial->SetScalarParameterValue(TEXT("EmissiveStrength"), 5.5f);
		break;
	case EQRBossPhase::Phase3:
		ArmsRotationSpeed = 105.0f;
		if (CoreMaterial) CoreMaterial->SetScalarParameterValue(TEXT("EmissiveStrength"), 10.0f);
		EnablePhaseThreePillarPulse();
		break;
	case EQRBossPhase::Dead:
	default:
		ArmsRotationSpeed = 0.0f;
		break;
	}
}

void AQRBossSentinel::EnablePhaseThreePillarPulse()
{
	if (!GetWorld() || !PillarPulseMaterials.IsEmpty())
	{
		return;
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Components(*It);
		for (UHierarchicalInstancedStaticMeshComponent* Component : Components)
		{
			if (!Component || !Component->GetName().Contains(TEXT("Pillar")))
			{
				continue;
			}
			for (int32 MaterialIndex = 0; MaterialIndex < Component->GetNumMaterials(); ++MaterialIndex)
			{
				if (UMaterialInstanceDynamic* Material = Component->CreateAndSetMaterialInstanceDynamic(MaterialIndex))
				{
					PillarPulseMaterials.AddUnique(Material);
				}
			}
		}
	}
}

void AQRBossSentinel::NotifyBossMusic(const int32 Phase)
{
	OnBGMPhaseRequested.Broadcast(Phase);
	for (TActorIterator<AQRBGMDirector> It(GetWorld()); It; ++It)
	{
		It->SetCombatIntensity(Phase > 0 ? 1.0f : 0.0f);
		It->SetBossPhase(Phase);
		break;
	}
}

void AQRBossSentinel::UpdateBossHUD(
	const float CurrentHealth,
	const float Maximum,
	const bool bVisible) const
{
	if (APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AQRHUD* HUD = Cast<AQRHUD>(Controller->GetHUD()))
		{
			HUD->SetBossHealth(QRBossConstants::BossDisplayName, CurrentHealth, Maximum, bVisible);
		}
	}
}

void AQRBossSentinel::PlayBossSFX(
	const FName SoundId,
	const FVector& Location,
	const float Volume) const
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UQRAudioSubsystem* Audio = GameInstance->GetSubsystem<UQRAudioSubsystem>())
		{
			Audio->PlaySFXAtLocation(SoundId, Location, Volume);
		}
	}
}

void AQRBossSentinel::BindToPlayerDeath()
{
	AActor* Player = GetPlayerActor();
	UQRHealthComponent* PlayerHealth = Player ? Player->FindComponentByClass<UQRHealthComponent>() : nullptr;
	if (!PlayerHealth || BoundPlayerHealth.Get() == PlayerHealth)
	{
		return;
	}
	UnbindFromPlayerDeath();
	BoundPlayerHealth = PlayerHealth;
	PlayerHealth->OnDeath.AddUObject(this, &AQRBossSentinel::HandlePlayerDefeated);
}

void AQRBossSentinel::UnbindFromPlayerDeath()
{
	if (BoundPlayerHealth.IsValid())
	{
		BoundPlayerHealth->OnDeath.RemoveAll(this);
	}
	BoundPlayerHealth.Reset();
}

void AQRBossSentinel::HandlePlayerDefeated(AActor* DefeatedActor)
{
	(void)DefeatedActor;
	StopForPlayerDefeat();
}

void AQRBossSentinel::HandleHealthChanged(const float CurrentHealth, const float Maximum)
{
	OnBossHealthChanged.Broadcast(CurrentHealth, Maximum);
	UpdateBossHUD(CurrentHealth, Maximum, bCombatActive);
	EvaluateHealthAndAdvancePhase();
}

void AQRBossSentinel::HandleBossDeath(AActor* DeadActor)
{
	(void)DeadActor;
	if (bVictorySequenceStarted)
	{
		return;
	}

	bVictorySequenceStarted = true;
	bCombatActive = false;
	bAttackInProgress = false;
	bInPhaseTransition = false;
	CurrentPhase = EQRBossPhase::Dead;
	ApplyPhasePresentation();
	Health->SetInvulnerable(true);
	DamageCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetWorldTimerManager().ClearAllTimersForObject(this);
	DestroyActiveWarnings();
	DestroyEnemyProjectiles(false);
	DestroyRemainingMinions();

	if (UQRCombatFeedbackSubsystem* Feedback = GetWorld()->GetSubsystem<UQRCombatFeedbackSubsystem>())
	{
		Feedback->SpawnBurst(CoreMesh ? CoreMesh->GetComponentLocation() : GetActorLocation(), EQRTeam::Enemy, 12);
		Feedback->RequestHitStop(0.8f, 0.35f);
	}
	if (CoreMesh)
	{
		CoreMesh->SetVisibility(false, true);
	}

	OnBGMPhaseRequested.Broadcast(0);
	for (TActorIterator<AQRBGMDirector> It(GetWorld()); It; ++It)
	{
		It->SetBossPhase(0);
		It->FadeToVictory();
		break;
	}

	// TimerManager advances in dilated time. 0.8 s at 0.35 plus 0.4 s at 1.0
	// equals 0.68 game seconds and preserves the specified 1.2 real-second reveal.
	constexpr float VictoryDelayInDilatedGameSeconds = 0.68f;
	GetWorldTimerManager().SetTimer(
		VictoryTimerHandle,
		this,
		&AQRBossSentinel::CompleteVictory,
		VictoryDelayInDilatedGameSeconds,
		false);
	UE_LOG(LogQuarterRun, Display, TEXT("Foundry Sentinel defeated; victory sequence started."));
}

void AQRBossSentinel::CompleteVictory()
{
	if (bVictoryBroadcast)
	{
		return;
	}
	bVictoryBroadcast = true;
	UpdateBossHUD(0.0f, Health ? Health->GetMaxHealth() : MaximumHealth, false);
	// GameMode owns the single victory/level-travel path through this delegate.
	OnVictoryRequested.Broadcast();
}

void AQRBossSentinel::ResolveEnemyClasses()
{
	if (!MeleeEnemyClass)
	{
		MeleeEnemyClass = StaticLoadClass(
			AActor::StaticClass(),
			nullptr,
			TEXT("/Script/QuarterRun.QRMeleeEnemy"));
	}
	if (!RangedEnemyClass)
	{
		RangedEnemyClass = StaticLoadClass(
			AActor::StaticClass(),
			nullptr,
			TEXT("/Script/QuarterRun.QRRangedEnemy"));
	}
}

void AQRBossSentinel::SummonPhaseTwoMinions()
{
	ResolveEnemyClasses();
	for (int32 Index = 0; Index < 4; ++Index)
	{
		SpawnMinion(MeleeEnemyClass, Index, 6);
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		SpawnMinion(RangedEnemyClass, Index + 4, 6);
	}
}

void AQRBossSentinel::SummonPhaseThreeReinforcements()
{
	if (!CanAttack() || CurrentPhase != EQRBossPhase::Phase3)
	{
		return;
	}
	ResolveEnemyClasses();
	const int32 AvailableSlots = FMath::Max(0, 8 - CountOrdinaryMinions());
	const int32 SpawnCount = FMath::Min(2, AvailableSlots);
	for (int32 Index = 0; Index < SpawnCount; ++Index)
	{
		SpawnMinion(MeleeEnemyClass, SpawnedMinions.Num() + Index, 8);
	}
}

AActor* AQRBossSentinel::SpawnMinion(
	const TSubclassOf<AActor> MinionClass,
	const int32 FormationIndex,
	const int32 FormationCount)
{
	if (!GetWorld() || !MinionClass)
	{
		UE_LOG(LogQuarterRun, Warning, TEXT("Foundry Sentinel could not resolve a minion class."));
		return nullptr;
	}

	const float Angle = (360.0f / FMath::Max(1, FormationCount)) * static_cast<float>(FormationIndex);
	const FVector Direction = FRotator(0.0f, Angle, 0.0f).Vector();
	FVector SpawnLocation = GetActorLocation() + Direction * 560.0f;
	SpawnLocation.Z = FMath::Max(80.0f, GetActorLocation().Z);
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AActor* Minion = GetWorld()->SpawnActor<AActor>(MinionClass, SpawnLocation, (-Direction).Rotation(), SpawnParameters);
	if (Minion)
	{
		Minion->Tags.AddUnique(QRBossConstants::TeamEnemy);
		SpawnedMinions.Add(Minion);
		if (AQREnemyBase* Enemy = Cast<AQREnemyBase>(Minion))
		{
			for (TActorIterator<AQRWaveDirector> It(GetWorld()); It; ++It)
			{
				Enemy->SetWaveDirector(*It);
				break;
			}
		}
	}
	return Minion;
}

int32 AQRBossSentinel::CountOrdinaryMinions() const
{
	int32 Count = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsValid(Actor) || Actor == this || Actor->IsA<AQRBossSentinel>() || Actor->IsA<AQRProjectile>())
		{
			continue;
		}
		const FString ClassName = Actor->GetClass()->GetName();
		const bool bOrdinaryClass = ClassName.Contains(TEXT("Melee"))
			|| ClassName.Contains(TEXT("Ranged"))
			|| ClassName.Contains(TEXT("Crawler"))
			|| ClassName.Contains(TEXT("Spitter"));
		if (bOrdinaryClass && Actor->ActorHasTag(QRBossConstants::TeamEnemy))
		{
			++Count;
		}
	}
	return Count;
}

void AQRBossSentinel::DestroyRemainingMinions()
{
	for (const TWeakObjectPtr<AActor>& Minion : SpawnedMinions)
	{
		if (Minion.IsValid())
		{
			Minion->Destroy();
		}
	}
	SpawnedMinions.Reset();

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsValid(Actor) || Actor == this || Actor->IsA<AQRBossSentinel>() || Actor->IsA<AQRProjectile>())
		{
			continue;
		}
		if (Actor->ActorHasTag(QRBossConstants::TeamEnemy)
			&& Actor->FindComponentByClass<UQRHealthComponent>())
		{
			Actor->Destroy();
		}
	}
}

void AQRBossSentinel::DestroyEnemyProjectiles(const bool bOnlyNearPlayer)
{
	const AActor* Player = GetPlayerActor();
	const FVector PlayerLocation = Player ? Player->GetActorLocation() : FVector::ZeroVector;
	for (TActorIterator<AQRProjectile> It(GetWorld()); It; ++It)
	{
		AQRProjectile* Projectile = *It;
		if (!IsValid(Projectile) || Projectile->GetTeam() != EQRTeam::Enemy)
		{
			continue;
		}
		if (!bOnlyNearPlayer || (Player
			&& FVector::DistSquared2D(Projectile->GetActorLocation(), PlayerLocation)
				<= FMath::Square(PhaseProjectileClearRadius)))
		{
			Projectile->Destroy();
		}
	}
	SpawnedProjectiles.RemoveAll([](const TWeakObjectPtr<AQRProjectile>& Projectile)
	{
		return !Projectile.IsValid();
	});
}

void AQRBossSentinel::DestroyActiveWarnings()
{
	for (const TWeakObjectPtr<AQRWarningDecalActor>& Warning : ActiveWarnings)
	{
		if (Warning.IsValid())
		{
			Warning->Destroy();
		}
	}
	ActiveWarnings.Reset();
}
