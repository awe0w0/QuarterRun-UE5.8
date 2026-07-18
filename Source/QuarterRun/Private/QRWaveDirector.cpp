#include "QRWaveDirector.h"

#include "QuarterRun.h"
#include "QREliteEnemy.h"
#include "QREnemyBase.h"
#include "QRGameInstance.h"
#include "QRMeleeEnemy.h"
#include "QRPlayerPawn.h"
#include "QRRangedEnemy.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace
{
	FQRSpawnBatch MakeBatch(
		const int32 Melee,
		const int32 Ranged,
		const int32 Elite,
		const float DelayBefore = 0.0f)
	{
		FQRSpawnBatch Batch;
		Batch.MeleeCount = Melee;
		Batch.RangedCount = Ranged;
		Batch.EliteCount = Elite;
		Batch.DelayBefore = DelayBefore;
		return Batch;
	}
}

AQRWaveDirector::AQRWaveDirector()
{
	PrimaryActorTick.bCanEverTick = false;
	MeleeEnemyClass = AQRMeleeEnemy::StaticClass();
	RangedEnemyClass = AQRRangedEnemy::StaticClass();
	EliteEnemyClass = AQREliteEnemy::StaticClass();
	Tags.Add(TEXT("WaveDirector"));
}

void AQRWaveDirector::BeginPlay()
{
	Super::BeginPlay();
	WavePlans = BuildDefaultWavePlans();

	int32 Seed = 2406;
	if (const UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
	{
		if (GameInstance->IsSmokeTest())
		{
			Seed = GameInstance->GetSmokeSeed();
		}
	}
	RandomStream.Initialize(Seed);

	if (bAutoStart)
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &AQRWaveDirector::StartRun);
	}
}

void AQRWaveDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bEndingPlay = true;
	GetWorldTimerManager().ClearAllTimersForObject(this);
	LivingEnemies.Reset();
	OnRunStateChanged.Clear();
	OnWaveStatusChanged.Clear();
	OnUpgradeRequested.Clear();
	OnBossRequested.Clear();
	OnIntensityRequested.Clear();
	OnTutorialHint.Clear();
	Super::EndPlay(EndPlayReason);
}

void AQRWaveDirector::StartRun()
{
	if (bRunStarted || bEndingPlay || WavePlans.Num() != 4)
	{
		return;
	}

	bRunStarted = true;
	CurrentPlanIndex = INDEX_NONE;
	CurrentBatchIndex = INDEX_NONE;
	CurrentWaveId = TEXT("Intro");
	SetRunState(EQRRunState::Intro);
	BroadcastStatus();
	OnTutorialHint.Broadcast(FText::FromString(TEXT("CRYSTAL FOUNDRY")));
	GetWorldTimerManager().SetTimer(
		IntroTimer,
		FTimerDelegate::CreateUObject(this, &AQRWaveDirector::BeginPlan, 0),
		ScaleWaitTime(1.0f),
		false);
}

void AQRWaveDirector::RegisterEnemy(AQREnemyBase* Enemy)
{
	if (bEndingPlay || !IsValid(Enemy) || Enemy->IsDead())
	{
		return;
	}

	bool bAlreadyRegistered = false;
	LivingEnemies.Add(TWeakObjectPtr<AQREnemyBase>(Enemy), &bAlreadyRegistered);
	if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
	{
		GameInstance->SetObservedEnemyCount(GetLivingEnemyCount());
	}
	if (!bAlreadyRegistered)
	{
		BroadcastStatus();
	}
}

void AQRWaveDirector::UnregisterEnemy(AQREnemyBase* Enemy)
{
	if (!Enemy)
	{
		return;
	}

	const int32 Removed = LivingEnemies.Remove(TWeakObjectPtr<AQREnemyBase>(Enemy));
	PruneLivingEnemies();
	if (Removed <= 0 || bEndingPlay)
	{
		return;
	}

	BroadcastStatus();
	if (HasPendingSpawns())
	{
		ProcessPendingSpawns();
	}
	else if (!bSpawningBatch)
	{
		EvaluateProgression();
	}
}

void AQRWaveDirector::SetUpgradeSelectionActive(const bool bActive)
{
	bUpgradeSelectionActive = bActive;
	if (!bActive && !bWaitingForUpgrade)
	{
		if (HasPendingSpawns())
		{
			ProcessPendingSpawns();
		}
		else
		{
			EvaluateProgression();
		}
	}
}

void AQRWaveDirector::NotifyUpgradeSelectionComplete()
{
	if (!bWaitingForUpgrade || bEndingPlay)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(SmokeUpgradeTimer);
	bWaitingForUpgrade = false;
	bUpgradeSelectionActive = false;
	BeginPlan(CurrentPlanIndex + 1);
}

void AQRWaveDirector::NotifyBossDefeated()
{
	if (RunState != EQRRunState::BossFight || bEndingPlay)
	{
		return;
	}
	CurrentWaveId = TEXT("Victory");
	SetRunState(EQRRunState::Victory);
	BroadcastStatus();
}

void AQRWaveDirector::NotifyPlayerDefeated()
{
	if (RunState == EQRRunState::Victory || RunState == EQRRunState::Defeat || bEndingPlay)
	{
		return;
	}
	GetWorldTimerManager().ClearAllTimersForObject(this);
	PendingMelee = 0;
	PendingRanged = 0;
	PendingElite = 0;
	bTimedBatchPending = false;
	CurrentWaveId = TEXT("Defeat");
	SetRunState(EQRRunState::Defeat);
	BroadcastStatus();
}

void AQRWaveDirector::SetWaitTimeScale(const float InTimeScale)
{
	ManualWaitTimeScale = FMath::Clamp(InTimeScale, 0.1f, 32.0f);
}

int32 AQRWaveDirector::GetLivingEnemyCount() const
{
	PruneLivingEnemies();
	return FMath::Max(0, LivingEnemies.Num());
}

TArray<FQRWavePlan> AQRWaveDirector::BuildDefaultWavePlans()
{
	TArray<FQRWavePlan> Plans;
	Plans.Reserve(4);

	FQRWavePlan Tutorial;
	Tutorial.WaveId = TEXT("Tutorial");
	Tutorial.Batches = {MakeBatch(3, 0, 0), MakeBatch(5, 0, 0)};
	Plans.Add(Tutorial);

	FQRWavePlan Mixed;
	Mixed.WaveId = TEXT("Mixed");
	Mixed.Batches = {
		MakeBatch(6, 0, 0),
		MakeBatch(6, 2, 0, 8.0f),
		MakeBatch(4, 3, 0)};
	Mixed.bGrantUpgradeAfter = true;
	Plans.Add(Mixed);

	FQRWavePlan Elite;
	Elite.WaveId = TEXT("Elite");
	Elite.Batches = {
		MakeBatch(10, 4, 0),
		MakeBatch(6, 0, 0),
		MakeBatch(6, 4, 2)};
	Elite.bGrantUpgradeAfter = true;
	Plans.Add(Elite);

	FQRWavePlan Boss;
	Boss.WaveId = TEXT("Boss");
	Plans.Add(Boss);
	return Plans;
}

void AQRWaveDirector::SetRunState(const EQRRunState NewState)
{
	if (RunState == NewState)
	{
		return;
	}
	const EQRRunState PreviousState = RunState;
	RunState = NewState;
	OnRunStateChanged.Broadcast(PreviousState, RunState);

	float Intensity = 0.0f;
	switch (RunState)
	{
	case EQRRunState::TutorialWave: Intensity = 0.35f; break;
	case EQRRunState::MixedWave: Intensity = 0.65f; break;
	case EQRRunState::EliteWave: Intensity = 1.0f; break;
	case EQRRunState::BossIntro:
	case EQRRunState::BossFight: Intensity = 0.90f; break;
	default: break;
	}
	OnIntensityRequested.Broadcast(Intensity);
}

void AQRWaveDirector::BeginPlan(const int32 PlanIndex)
{
	if (bEndingPlay || !WavePlans.IsValidIndex(PlanIndex))
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(ScheduledBatchTimer);
	GetWorldTimerManager().ClearTimer(SpawnRetryTimer);
	CurrentPlanIndex = PlanIndex;
	CurrentBatchIndex = INDEX_NONE;
	CurrentWaveId = WavePlans[PlanIndex].WaveId;
	PendingMelee = PendingRanged = PendingElite = 0;
	bSpawningBatch = false;
	bTimedBatchPending = false;
	bUpgradeSelectionActive = false;
	bEliteReinforcementsSpawned = false;
	bEliteFinalBatchSpawned = false;

	switch (PlanIndex)
	{
	case 0:
		SetRunState(EQRRunState::TutorialWave);
		TutorialHintIndex = 0;
		EmitNextTutorialHint();
		BeginSpawnBatch(0);
		break;

	case 1:
		SetRunState(EQRRunState::MixedWave);
		BeginSpawnBatch(0);
		bTimedBatchPending = true;
		GetWorldTimerManager().SetTimer(
			ScheduledBatchTimer,
			this,
			&AQRWaveDirector::SpawnMixedTimedBatch,
			ScaleWaitTime(WavePlans[1].Batches[1].DelayBefore),
			false);
		break;

	case 2:
		SetRunState(EQRRunState::EliteWave);
		BeginSpawnBatch(0);
		break;

	case 3:
		SetRunState(EQRRunState::BossIntro);
		bBossRequested = false;
		BroadcastStatus();
		GetWorldTimerManager().SetTimer(
			BossIntroTimer,
			this,
			&AQRWaveDirector::StartBossFight,
			ScaleWaitTime(2.0f),
			false);
		break;

	default:
		break;
	}
	BroadcastStatus();
}

void AQRWaveDirector::CompleteCurrentPlan()
{
	if (!WavePlans.IsValidIndex(CurrentPlanIndex) || bEndingPlay)
	{
		return;
	}
	if (WavePlans[CurrentPlanIndex].bGrantUpgradeAfter)
	{
		RequestUpgrade();
	}
	else
	{
		BeginPlan(CurrentPlanIndex + 1);
	}
}

void AQRWaveDirector::BeginSpawnBatch(const int32 BatchIndex)
{
	if (!WavePlans.IsValidIndex(CurrentPlanIndex)
		|| !WavePlans[CurrentPlanIndex].Batches.IsValidIndex(BatchIndex)
		|| bEndingPlay)
	{
		return;
	}

	CurrentBatchIndex = BatchIndex;
	const FQRSpawnBatch& Batch = WavePlans[CurrentPlanIndex].Batches[BatchIndex];
	PendingMelee += FMath::Max(0, Batch.MeleeCount);
	PendingRanged += FMath::Max(0, Batch.RangedCount);
	PendingElite += FMath::Max(0, Batch.EliteCount);
	bSpawningBatch = true;
	ProcessPendingSpawns();
}

void AQRWaveDirector::ProcessPendingSpawns()
{
	if (bEndingPlay || bUpgradeSelectionActive)
	{
		ScheduleSpawnRetry();
		return;
	}

	while (HasPendingSpawns() && GetLivingEnemyCount() < MaxAliveEnemies)
	{
		bool bSpawned = false;
		if (PendingMelee > 0)
		{
			bSpawned = SpawnOneEnemy(MeleeEnemyClass, TEXT("Melee"));
			if (bSpawned) --PendingMelee;
		}
		else if (PendingRanged > 0)
		{
			bSpawned = SpawnOneEnemy(RangedEnemyClass, TEXT("Ranged"));
			if (bSpawned) --PendingRanged;
		}
		else if (PendingElite > 0)
		{
			bSpawned = SpawnOneEnemy(EliteEnemyClass, TEXT("Elite"));
			if (bSpawned) --PendingElite;
		}

		if (!bSpawned)
		{
			++ConsecutiveSpawnFailures;
			UE_LOG(LogQuarterRun, Error, TEXT("WaveDirector failed to spawn a pending enemy (%d consecutive failures)."),
				ConsecutiveSpawnFailures);
			if (ConsecutiveSpawnFailures >= 5)
			{
				if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>();
					GameInstance && GameInstance->IsSmokeTest())
				{
					GameInstance->FailSmokeTest(TEXT("WaveDirector could not spawn a required enemy after five retries"));
					return;
				}
			}
			ScheduleSpawnRetry();
			return;
		}
		ConsecutiveSpawnFailures = 0;
	}

	if (HasPendingSpawns())
	{
		ScheduleSpawnRetry();
		return;
	}

	GetWorldTimerManager().ClearTimer(SpawnRetryTimer);
	bSpawningBatch = false;
	BroadcastStatus();
	EvaluateProgression();
}

bool AQRWaveDirector::SpawnOneEnemy(const TSubclassOf<AQREnemyBase> EnemyClass, const FName EnemyType)
{
	if (!GetWorld() || !EnemyClass)
	{
		return false;
	}

	const FVector SpawnLocation = ChooseSpawnPoint();
	FVector FacingDirection = FVector::ZeroVector;
	if (const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
	{
		if (const APawn* PlayerPawn = PlayerController->GetPawn())
		{
			FacingDirection = PlayerPawn->GetActorLocation() - SpawnLocation;
			FacingDirection.Z = 0.0f;
		}
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AQREnemyBase* Enemy = GetWorld()->SpawnActor<AQREnemyBase>(
		EnemyClass,
		SpawnLocation,
		FacingDirection.IsNearlyZero() ? FRotator::ZeroRotator : FacingDirection.Rotation(),
		SpawnParameters);
	if (!Enemy)
	{
		return false;
	}

	Enemy->SetWaveDirector(this);
	if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
	{
		GameInstance->MarkEnemyTypeSeen(EnemyType.ToString());
		GameInstance->SetObservedEnemyCount(GetLivingEnemyCount());
	}
	return true;
}

FVector AQRWaveDirector::ChooseSpawnPoint()
{
	FVector PlayerLocation = FVector::ZeroVector;
	bool bHasPlayer = false;
	if (GetWorld())
	{
		if (const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
		{
			if (const APawn* PlayerPawn = PlayerController->GetPawn())
			{
				PlayerLocation = PlayerPawn->GetActorLocation();
				bHasPlayer = true;
			}
		}
	}

	for (int32 Attempt = 0; Attempt < 16; ++Attempt)
	{
		int32 Sector = RandomStream.RandRange(0, 6);
		if (LastSpawnSector != INDEX_NONE && Sector >= LastSpawnSector)
		{
			++Sector;
		}
		Sector %= 8;
		const float AngleDegrees = static_cast<float>(Sector) * 45.0f + RandomStream.FRandRange(-8.0f, 8.0f);
		const float Radius = RandomStream.FRandRange(1825.0f, 2150.0f);
		const FVector Candidate(
			FMath::Cos(FMath::DegreesToRadians(AngleDegrees)) * Radius,
			FMath::Sin(FMath::DegreesToRadians(AngleDegrees)) * Radius,
			82.0f);
		if (!bHasPlayer || FVector::DistSquared2D(Candidate, PlayerLocation) >= FMath::Square(900.0f))
		{
			LastSpawnSector = Sector;
			return Candidate;
		}
	}

	int32 BestSector = 0;
	float BestDistanceSquared = -1.0f;
	FVector BestLocation(2050.0f, 0.0f, 82.0f);
	for (int32 Sector = 0; Sector < 8; ++Sector)
	{
		if (Sector == LastSpawnSector)
		{
			continue;
		}
		const float AngleRadians = FMath::DegreesToRadians(static_cast<float>(Sector) * 45.0f);
		const FVector Candidate(FMath::Cos(AngleRadians) * 2050.0f, FMath::Sin(AngleRadians) * 2050.0f, 82.0f);
		const float DistanceSquared = FVector::DistSquared2D(Candidate, PlayerLocation);
		if (DistanceSquared > BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			BestSector = Sector;
			BestLocation = Candidate;
		}
	}
	LastSpawnSector = BestSector;
	return BestLocation;
}

void AQRWaveDirector::SpawnMixedTimedBatch()
{
	if (bEndingPlay || CurrentPlanIndex != 1)
	{
		return;
	}
	if (bUpgradeSelectionActive)
	{
		GetWorldTimerManager().SetTimer(
			ScheduledBatchTimer,
			this,
			&AQRWaveDirector::SpawnMixedTimedBatch,
			ScaleWaitTime(0.25f),
			false);
		return;
	}
	bTimedBatchPending = false;
	BeginSpawnBatch(1);
}

void AQRWaveDirector::EvaluateProgression()
{
	if (bEndingPlay
		|| !bRunStarted
		|| bSpawningBatch
		|| HasPendingSpawns()
		|| bUpgradeSelectionActive
		|| bWaitingForUpgrade
		|| !WavePlans.IsValidIndex(CurrentPlanIndex))
	{
		return;
	}

	const int32 LivingCount = GetLivingEnemyCount();
	switch (CurrentPlanIndex)
	{
	case 0:
		if (LivingCount == 0 && CurrentBatchIndex == 0)
		{
			BeginSpawnBatch(1);
		}
		else if (LivingCount == 0 && CurrentBatchIndex == 1)
		{
			CompleteCurrentPlan();
		}
		break;

	case 1:
		if (!bTimedBatchPending && LivingCount == 0 && CurrentBatchIndex == 1)
		{
			BeginSpawnBatch(2);
		}
		else if (!bTimedBatchPending && LivingCount == 0 && CurrentBatchIndex == 2)
		{
			CompleteCurrentPlan();
		}
		break;

	case 2:
		if (!bEliteReinforcementsSpawned && CurrentBatchIndex == 0 && LivingCount <= 7)
		{
			bEliteReinforcementsSpawned = true;
			BeginSpawnBatch(1);
		}
		else if (bEliteReinforcementsSpawned && !bEliteFinalBatchSpawned && LivingCount == 0)
		{
			bEliteFinalBatchSpawned = true;
			BeginSpawnBatch(2);
		}
		else if (bEliteFinalBatchSpawned && LivingCount == 0 && CurrentBatchIndex == 2)
		{
			CompleteCurrentPlan();
		}
		break;

	default:
		break;
	}
}

void AQRWaveDirector::RequestUpgrade()
{
	if (bWaitingForUpgrade || bEndingPlay)
	{
		return;
	}
	bWaitingForUpgrade = true;
	bUpgradeSelectionActive = true;
	++UpgradeNodeIndex;
	OnUpgradeRequested.Broadcast(UpgradeNodeIndex);
	BroadcastStatus();

	if (const UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
	{
		if (GameInstance->IsSmokeTest())
		{
			GetWorldTimerManager().SetTimer(
				SmokeUpgradeTimer,
				this,
				&AQRWaveDirector::AutoResolveSmokeUpgrade,
				ScaleWaitTime(0.25f),
				false);
		}
	}
}

void AQRWaveDirector::AutoResolveSmokeUpgrade()
{
	if (!bWaitingForUpgrade)
	{
		return;
	}
	if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
	{
		GameInstance->MarkUpgradeSelected();
	}
	NotifyUpgradeSelectionComplete();
}

void AQRWaveDirector::StartBossFight()
{
	if (bEndingPlay || CurrentPlanIndex != 3 || bBossRequested)
	{
		return;
	}
	bBossRequested = true;
	SetRunState(EQRRunState::BossFight);
	OnBossRequested.Broadcast(BossSpawnLocation);
	BroadcastStatus();
}

void AQRWaveDirector::EmitNextTutorialHint()
{
	static const TCHAR* Hints[] = {
		TEXT("WASD MOVE"),
		TEXT("AIM WITH MOUSE - LEFT CLICK TO FIRE"),
		TEXT("SPACE DASH"),
		TEXT("Q RELEASE PULSE")};
	constexpr int32 HintCount = UE_ARRAY_COUNT(Hints);
	if (TutorialHintIndex >= HintCount || bEndingPlay)
	{
		return;
	}

	OnTutorialHint.Broadcast(FText::FromString(Hints[TutorialHintIndex++]));
	if (TutorialHintIndex < HintCount)
	{
		GetWorldTimerManager().SetTimer(
			TutorialHintTimer,
			this,
			&AQRWaveDirector::EmitNextTutorialHint,
			ScaleWaitTime(1.2f),
			false);
	}
}

void AQRWaveDirector::BroadcastStatus()
{
	OnWaveStatusChanged.Broadcast(RunState, CurrentWaveId, GetLivingEnemyCount());
}

void AQRWaveDirector::ScheduleSpawnRetry()
{
	if (!GetWorldTimerManager().IsTimerActive(SpawnRetryTimer))
	{
		GetWorldTimerManager().SetTimer(
			SpawnRetryTimer,
			this,
			&AQRWaveDirector::ProcessPendingSpawns,
			ScaleWaitTime(0.25f),
			false);
	}
}

void AQRWaveDirector::PruneLivingEnemies() const
{
	for (auto It = LivingEnemies.CreateIterator(); It; ++It)
	{
		if (!It->IsValid() || It->Get()->IsDead())
		{
			It.RemoveCurrent();
		}
	}
}

float AQRWaveDirector::ScaleWaitTime(const float Seconds) const
{
	float Divisor = ManualWaitTimeScale;
	if (const UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
	{
		if (GameInstance->IsSmokeTest())
		{
			Divisor *= GameInstance->GetSmokeTimeScale();
		}
	}
	return FMath::Max(0.01f, Seconds / FMath::Max(0.1f, Divisor));
}

bool AQRWaveDirector::HasPendingSpawns() const
{
	return PendingMelee > 0 || PendingRanged > 0 || PendingElite > 0;
}
