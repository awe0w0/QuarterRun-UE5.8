#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRTypes.h"

#include "QRWaveDirector.generated.h"

class AQREnemyBase;
class AQREliteEnemy;
class AQRMeleeEnemy;
class AQRPlayerPawn;
class AQRRangedEnemy;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FQRRunStateChangedSignature,
	EQRRunState, PreviousState,
	EQRRunState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FQRWaveStatusSignature,
	EQRRunState, RunState,
	FName, WaveId,
	int32, RemainingEnemies);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRUpgradeNodeRequestedSignature, int32, UpgradeNodeIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRBossRequestedSignature, FVector, SpawnLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRWaveIntensitySignature, float, Intensity);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRTutorialHintSignature, FText, HintText);

/** Timer-driven four-segment flow. It has no HUD, GameMode, upgrade or boss hard dependency. */
UCLASS()
class QUARTERRUN_API AQRWaveDirector : public AActor
{
	GENERATED_BODY()

public:
	AQRWaveDirector();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Wave")
	void StartRun();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Wave")
	void RegisterEnemy(AQREnemyBase* Enemy);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Wave")
	void UnregisterEnemy(AQREnemyBase* Enemy);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Wave")
	void SetUpgradeSelectionActive(bool bActive);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Wave")
	void NotifyUpgradeSelectionComplete();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Wave")
	void NotifyBossDefeated();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Wave")
	void NotifyPlayerDefeated();

	/** Additional wait divisor for deterministic tests; smoke scaling is applied on top. */
	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Wave|Test")
	void SetWaitTimeScale(float InTimeScale);

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Wave")
	EQRRunState GetRunState() const { return RunState; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Wave")
	FName GetCurrentWaveId() const { return CurrentWaveId; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Wave")
	int32 GetLivingEnemyCount() const;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Wave")
	int32 GetMaximumLivingEnemies() const { return MaxAliveEnemies; }

	const TSet<TWeakObjectPtr<AQREnemyBase>>& GetLivingEnemies() const { return LivingEnemies; }
	const TArray<FQRWavePlan>& GetWavePlans() const { return WavePlans; }

	/** Pure construction entry point used by QuarterRun.Core.WavePlan. */
	static TArray<FQRWavePlan> BuildDefaultWavePlans();
	static constexpr int32 GetDefaultMaxAliveEnemies() { return 28; }

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Wave")
	FQRRunStateChangedSignature OnRunStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Wave")
	FQRWaveStatusSignature OnWaveStatusChanged;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Wave")
	FQRUpgradeNodeRequestedSignature OnUpgradeRequested;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Wave")
	FQRBossRequestedSignature OnBossRequested;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Wave")
	FQRWaveIntensitySignature OnIntensityRequested;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Wave")
	FQRTutorialHintSignature OnTutorialHint;

protected:
	UPROPERTY(EditAnywhere, Category = "QuarterRun|Wave")
	bool bAutoStart = true;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Wave", meta = (ClampMin = "1", ClampMax = "32"))
	int32 MaxAliveEnemies = GetDefaultMaxAliveEnemies();

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Wave|Spawn")
	TSubclassOf<AQRMeleeEnemy> MeleeEnemyClass;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Wave|Spawn")
	TSubclassOf<AQRRangedEnemy> RangedEnemyClass;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Wave|Spawn")
	TSubclassOf<AQREliteEnemy> EliteEnemyClass;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Wave|Spawn")
	FVector BossSpawnLocation = FVector(0.0f, 900.0f, 120.0f);

private:
	void SetRunState(EQRRunState NewState);
	void BeginPlan(int32 PlanIndex);
	void CompleteCurrentPlan();
	void BeginSpawnBatch(int32 BatchIndex);
	void ProcessPendingSpawns();
	bool SpawnOneEnemy(TSubclassOf<AQREnemyBase> EnemyClass, FName EnemyType);
	FVector ChooseSpawnPoint();
	void SpawnMixedTimedBatch();
	void EvaluateProgression();
	void RequestUpgrade();
	void AutoResolveSmokeUpgrade();
	void StartBossFight();
	void EmitNextTutorialHint();
	void BroadcastStatus();
	void ScheduleSpawnRetry();
	void PruneLivingEnemies() const;
	float ScaleWaitTime(float Seconds) const;
	bool HasPendingSpawns() const;

	UPROPERTY(Transient)
	TArray<FQRWavePlan> WavePlans;

	mutable TSet<TWeakObjectPtr<AQREnemyBase>> LivingEnemies;
	FRandomStream RandomStream;
	EQRRunState RunState = EQRRunState::Intro;
	FName CurrentWaveId = NAME_None;
	int32 CurrentPlanIndex = INDEX_NONE;
	int32 CurrentBatchIndex = INDEX_NONE;
	int32 LastSpawnSector = INDEX_NONE;
	int32 PendingMelee = 0;
	int32 PendingRanged = 0;
	int32 PendingElite = 0;
	int32 UpgradeNodeIndex = 0;
	int32 TutorialHintIndex = 0;
	int32 ConsecutiveSpawnFailures = 0;
	float ManualWaitTimeScale = 1.0f;
	bool bRunStarted = false;
	bool bEndingPlay = false;
	bool bSpawningBatch = false;
	bool bTimedBatchPending = false;
	bool bUpgradeSelectionActive = false;
	bool bWaitingForUpgrade = false;
	bool bEliteReinforcementsSpawned = false;
	bool bEliteFinalBatchSpawned = false;
	bool bBossRequested = false;

	FTimerHandle IntroTimer;
	FTimerHandle ScheduledBatchTimer;
	FTimerHandle SpawnRetryTimer;
	FTimerHandle TutorialHintTimer;
	FTimerHandle SmokeUpgradeTimer;
	FTimerHandle BossIntroTimer;
};
