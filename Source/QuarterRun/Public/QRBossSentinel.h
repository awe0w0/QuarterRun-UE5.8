#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRTypes.h"

#include "QRBossSentinel.generated.h"

class AQRProjectile;
class AQRWarningDecalActor;
class UMaterialInstanceDynamic;
class UQRHealthComponent;
class USceneComponent;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** Ordered values make the phase resolver deterministic and monotonic. */
UENUM(BlueprintType)
enum class EQRBossPhase : uint8
{
	None = 0 UMETA(Hidden),
	Phase1 = 1 UMETA(DisplayName = "Phase 1"),
	Phase2 = 2 UMETA(DisplayName = "Phase 2"),
	Phase3 = 3 UMETA(DisplayName = "Phase 3"),
	Dead = 4 UMETA(DisplayName = "Dead")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRBossPhaseChangedSignature, int32, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FQRBossHealthChangedSignature,
	float,
	CurrentHealth,
	float,
	MaximumHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FQRBossVictorySignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRBossBGMPhaseSignature, int32, NewPhase);

/**
 * Foundry Sentinel: a three-piece, three-phase arena boss.
 *
 * Gameplay delays are driven exclusively by TimerManager. Tick is deliberately
 * limited to the component-only arm/core presentation described by the spec.
 */
UCLASS()
class QUARTERRUN_API AQRBossSentinel : public AActor
{
	GENERATED_BODY()

public:
	AQRBossSentinel();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Pure, world-independent phase logic used by runtime code and automation. */
	UFUNCTION(BlueprintPure, Category = "QuarterRun|Boss")
	static EQRBossPhase ResolvePhaseForHealthRatio(float HealthRatio, EQRBossPhase CurrentPhase);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Boss")
	void ActivateBoss();

	/** Called by the defeat flow; attacks and every enemy projectile stop at once. */
	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Boss")
	void StopForPlayerDefeat();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Boss|Attacks")
	void StartNextAttack();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Boss|Attacks")
	void StartRadialShards();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Boss|Attacks")
	void StartCoreSlam();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Boss|Attacks")
	void StartTrackingVolley();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Boss|Attacks")
	void StartSweepBeam();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Boss|Attacks")
	void StartShardMines();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Boss")
	void EnterPhase(int32 NewPhase);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Boss|Attacks")
	void FinishAttack();

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Boss")
	UQRHealthComponent* GetHealthComponent() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Boss")
	EQRBossPhase GetCurrentPhase() const { return CurrentPhase; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Boss")
	bool IsCombatActive() const { return bCombatActive; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Boss")
	bool HasVictoryTriggered() const { return bVictoryBroadcast; }

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Boss|Events")
	FQRBossPhaseChangedSignature OnPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Boss|Events")
	FQRBossHealthChangedSignature OnBossHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Boss|Events")
	FQRBossVictorySignature OnVictoryRequested;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Boss|Events")
	FQRBossBGMPhaseSignature OnBGMPhaseRequested;

private:
	bool CanAttack() const;
	bool BeginAttack(int32 Parts = 1);
	void CompleteAttackPart();
	void ScheduleNextAttack(float OverrideDelay = -1.0f);
	void CancelAttackState();
	void EvaluateHealthAndAdvancePhase();
	void EndPhaseTransition();

	void FireRadialWave(float AngleOffsetDegrees);
	void FireReverseRadialWave();
	void FireTrackingVolleyBurst();
	void StartCoreSlamTelegraph();
	void ResolveCoreSlam();
	void StartSweepTelegraph();
	void BeginSweepDamage();
	void AdvanceSweepDamage();
	void SpawnShardMineWarnings();
	void ResolveShardMines();
	void StartPhaseThreeRadialMines();
	void StartComboMineTelegraph();
	void FireComboReverseRadial();
	void ResolveComboMines();
	void StartPhaseThreeSweepSlam();

	AQRProjectile* SpawnEnemyProjectile(
		const FVector& Location,
		const FVector& Direction,
		float Damage,
		float Speed,
		float Lifetime = 5.0f);
	AQRWarningDecalActor* SpawnWarning(const FVector& Location, float Radius, float Duration);
	void SpawnSweepLineWarnings(const FVector& Direction);
	void ApplyDamageToActor(AActor* Target, float Damage) const;
	AActor* GetPlayerActor() const;
	FVector GetPredictedPlayerLocation(float PredictionSeconds) const;
	FVector ProjectToArenaFloor(const FVector& Location) const;

	void ResolveVisualAssets();
	void ApplyPhasePresentation();
	void EnablePhaseThreePillarPulse();
	void NotifyBossMusic(int32 Phase);
	void UpdateBossHUD(float CurrentHealth, float MaximumHealth, bool bVisible = true) const;
	void PlayBossSFX(FName SoundId, const FVector& Location, float Volume = 1.0f) const;

	void BindToPlayerDeath();
	void UnbindFromPlayerDeath();
	void HandlePlayerDefeated(AActor* DefeatedActor);
	void HandleHealthChanged(float CurrentHealth, float MaximumHealth);
	void HandleBossDeath(AActor* DeadActor);
	void CompleteVictory();

	void ResolveEnemyClasses();
	void SummonPhaseTwoMinions();
	void SummonPhaseThreeReinforcements();
	AActor* SpawnMinion(TSubclassOf<AActor> MinionClass, int32 FormationIndex, int32 FormationCount);
	int32 CountOrdinaryMinions() const;
	void DestroyRemainingMinions();
	void DestroyEnemyProjectiles(bool bOnlyNearPlayer);
	void DestroyActiveWarnings();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> ArmsMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> CoreMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USphereComponent> DamageCollision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UQRHealthComponent> Health;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Boss|Visual")
	TSoftObjectPtr<UStaticMesh> BaseMeshAsset;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Boss|Visual")
	TSoftObjectPtr<UStaticMesh> ArmsMeshAsset;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Boss|Visual")
	TSoftObjectPtr<UStaticMesh> CoreMeshAsset;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CoreMaterial;

	/** Dynamic materials taken from the arena's edge-pillar HISM in Phase 3. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> PillarPulseMaterials;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Boss|Spawning")
	TSubclassOf<AQRProjectile> ProjectileClass;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Boss|Spawning")
	TSubclassOf<AActor> MeleeEnemyClass;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Boss|Spawning")
	TSubclassOf<AActor> RangedEnemyClass;

	UPROPERTY(EditAnywhere, Category = "QuarterRun|Boss")
	bool bAutoActivateOnBeginPlay = true;

	UPROPERTY(EditAnywhere, Category = "QuarterRun|Boss", meta = (ClampMin = "0.0"))
	float MaximumHealth = 1500.0f;

	UPROPERTY(EditAnywhere, Category = "QuarterRun|Boss|Fairness", meta = (ClampMin = "0.0"))
	float PhaseTransitionInvulnerability = 1.5f;

	UPROPERTY(EditAnywhere, Category = "QuarterRun|Boss|Fairness", meta = (ClampMin = "0.0"))
	float PhaseProjectileClearRadius = 700.0f;

	UPROPERTY(VisibleInstanceOnly, Category = "QuarterRun|Boss")
	EQRBossPhase CurrentPhase = EQRBossPhase::Phase1;

	TSet<int32> EnteredPhases;
	TArray<TWeakObjectPtr<AQRProjectile>> SpawnedProjectiles;
	TArray<TWeakObjectPtr<AActor>> SpawnedMinions;
	TArray<TWeakObjectPtr<AQRWarningDecalActor>> ActiveWarnings;
	TArray<FVector> PendingMineLocations;
	TSet<TWeakObjectPtr<AActor>> SweepHitActors;
	TWeakObjectPtr<UQRHealthComponent> BoundPlayerHealth;

	FRandomStream AttackRandom;
	FTimerHandle AttackTimerHandle;
	FTimerHandle AttackStepTimerHandle;
	FTimerHandle SecondaryStepTimerHandle;
	FTimerHandle TransitionTimerHandle;
	FTimerHandle PhaseThreeSummonTimerHandle;
	FTimerHandle VictoryTimerHandle;

	float PresentationTime = 0.0f;
	float ArmsRotationSpeed = 35.0f;
	float SweepStartYaw = 0.0f;
	int32 SweepStepIndex = 0;
	int32 TrackingBurstsRemaining = 0;
	int32 PendingAttackParts = 0;
	int32 AttacksCompletedThisPhase = 0;
	int32 LastAttackIndex = INDEX_NONE;
	bool bCombatActive = false;
	bool bAttackInProgress = false;
	bool bInPhaseTransition = false;
	bool bSweepDamageActive = false;
	bool bSweepThenSlamCombo = false;
	bool bVictorySequenceStarted = false;
	bool bVictoryBroadcast = false;
	bool bSmokeMode = false;
};
