#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRTypes.h"

#include "QREnemyBase.generated.h"

class AQREnergyShard;
class AQRPlayerPawn;
class AQRWaveDirector;
class UMaterialInstanceDynamic;
class UQRHealthComponent;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EQREnemyState : uint8
{
	Spawn UMETA(DisplayName = "Spawn"),
	Seek UMETA(DisplayName = "Seek"),
	Telegraph UMETA(DisplayName = "Telegraph"),
	Attack UMETA(DisplayName = "Attack"),
	Recover UMETA(DisplayName = "Recover"),
	Dead UMETA(DisplayName = "Dead")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FQREnemyStateChangedSignature,
	class AQREnemyBase*, Enemy,
	EQREnemyState, PreviousState,
	EQREnemyState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FQREnemyTelegraphSignature,
	class AQREnemyBase*, Enemy,
	float, Duration,
	FVector, Direction);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FQREnemyDeathSignature,
	class AQREnemyBase*, Enemy,
	int32, ExperienceValue);

/** Shared lightweight enemy behavior: targeting, steering, bounds, health, feedback and drops. */
UCLASS(Abstract)
class QUARTERRUN_API AQREnemyBase : public AActor
{
	GENERATED_BODY()

public:
	AQREnemyBase();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Enemy")
	EQREnemyState GetEnemyState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Enemy")
	AQRPlayerPawn* GetTargetPlayer() const { return TargetPlayer.Get(); }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Enemy")
	UQRHealthComponent* GetHealthComponent() const { return HealthComponent; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Enemy")
	int32 GetExperienceValue() const { return ExperienceValue; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Enemy")
	bool IsDead() const;

	/** Exact directional damage entry point for attacks that know their source location. */
	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Enemy|Damage")
	virtual FQRDamageResult ReceiveDirectionalDamage(
		float Damage,
		FVector SourceLocation,
		AActor* SourceActor,
		EQRTeam SourceTeam = EQRTeam::Player);

	/** Zero-argument reflection hook used by the player's radial pulse. */
	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Enemy|Combat")
	virtual void InterruptAttackWindup();

	/** Called by the director and kept public to avoid a GameMode dependency. */
	void SetWaveDirector(AQRWaveDirector* InDirector);

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Enemy|State")
	FQREnemyStateChangedSignature OnEnemyStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Enemy|Feedback")
	FQREnemyTelegraphSignature OnAttackTelegraph;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Enemy|Feedback")
	FQREnemyDeathSignature OnEnemyDied;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRHealthComponent> HealthComponent;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Visual")
	TSoftObjectPtr<UStaticMesh> EnemyMeshAsset;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "QuarterRun|Enemy|Stats", meta = (ClampMin = "1.0"))
	float MaxHealth = 40.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "QuarterRun|Enemy|Stats", meta = (ClampMin = "0.0"))
	float MoveSpeed = 300.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "QuarterRun|Enemy|Stats", meta = (ClampMin = "0"))
	int32 ExperienceValue = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "QuarterRun|Enemy|Timing", meta = (ClampMin = "0.0"))
	float SpawnTime = 0.45f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "QuarterRun|Enemy|Timing", meta = (ClampMin = "0.0"))
	float AttackCooldown = 1.10f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Steering", meta = (ClampMin = "1.0"))
	float SeparationRadius = 145.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Steering", meta = (ClampMin = "0.0"))
	float SeparationStrength = 230.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Steering", meta = (ClampMin = "100.0"))
	float ArenaCircumradius = 2400.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Drop")
	TSubclassOf<AQREnergyShard> EnergyShardClass;

	/** Called after the non-attacking spawn window ends. */
	virtual void OnSpawnFinished();

	virtual void HandleHealthChanged(float CurrentHealth, float InMaxHealth);
	virtual void HandleDeath(AActor* DeadActor);

	void SetEnemyState(EQREnemyState NewState);
	void BeginTelegraph(float Duration, const FVector& Direction);
	void MoveWithSteering(const FVector& DesiredDirection, float DesiredSpeed, float DeltaSeconds);
	void FaceTarget(float DeltaSeconds, float TurnSpeed = 8.0f);
	bool ApplyDamageToTarget(float Damage) const;
	float GetTargetDistance2D() const;
	FVector GetPlanarDirectionToTarget() const;
	float GetWorldTimeSeconds() const;
	void SetCollisionRadius(float Radius);
	/** Baseline emissive used by telegraphs/weak points; hit flash temporarily overrides it. */
	void SetPresentationEmissiveStrength(float Strength);
	float GetDefaultEmissiveStrength() const { return DefaultEmissiveStrength; }
	float GetLastObservedHealth() const { return LastObservedHealth; }

	TWeakObjectPtr<AQRPlayerPawn> TargetPlayer;
	TWeakObjectPtr<AQRWaveDirector> WaveDirector;
	EQREnemyState State = EQREnemyState::Spawn;
	FTimerHandle StateTimer;

private:
	void AcquireTargetPlayer();
	void FindAndRegisterWaveDirector();
	void ResolveVisualMesh();
	void FlashOnHit();
	void ClearHitFlash();
	void DropEnergyShard();
	void FinalizeDeath();
	FVector ComputeSeparationVelocity() const;
	FVector ComputeBoundarySteering() const;
	void EnforceArenaBounds();

	float LastObservedHealth = 0.0f;
	float DefaultEmissiveStrength = 1.0f;
	float PresentationEmissiveStrength = 1.0f;
	float TargetRefreshRemaining = 0.0f;
	bool bDeathHandled = false;
	FTimerHandle HitFlashTimer;
	FTimerHandle DirectorRegistrationTimer;
	FTimerHandle DeathTimer;
};
