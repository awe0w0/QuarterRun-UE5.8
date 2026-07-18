#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "QRTypes.h"

#include "QRPlayerPawn.generated.h"

class AQRProjectile;
class UCameraComponent;
class UFloatingPawnMovement;
class UMaterialInstanceDynamic;
class UQRHealthComponent;
class USceneComponent;
class USphereComponent;
class USpringArmComponent;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQRCooldownsChangedSignature, float, DashRemaining, float, PulseRemaining);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRProjectileFiredSignature, AQRProjectile*, Projectile);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRRadialPulseHitSignature, AActor*, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQRExperienceChangedSignature, int32, Experience, int32, Level);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRLevelUpRequestedSignature, int32, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FQRPlayerDefeatedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FQRDashFinishedSignature);

/** Top-down Arc Core pawn with runtime-only combat state. */
UCLASS()
class QUARTERRUN_API AQRPlayerPawn : public APawn
{
	GENERATED_BODY()

public:
	AQRPlayerPawn();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Player|Input")
	void SetMoveInput(FVector2D Value);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Player|Input")
	void SetAimWorldPoint(FVector Point);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Player|Input")
	void SetAimDirection(FVector2D Value);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Player|Input")
	void SetFireHeld(bool bHeld);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Player|Combat")
	void TryDash();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Player|Combat")
	void TryRadialPulse();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Player|Progression")
	void ApplyUpgrade(EQRUpgradeId UpgradeId);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Player|Progression")
	void AddExperience(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Player|Health")
	FQRDamageResult ReceivePlayerDamage(float InDamage, AActor* Source);

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Player|Health")
	bool IsInvulnerable() const;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Player|State")
	bool IsDashing() const { return bIsDashing; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Player|State")
	bool IsFireHeld() const { return bFireHeld; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Player|Combat")
	float GetDashCooldownRemaining() const;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Player|Combat")
	float GetPulseCooldownRemaining() const;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Player|Combat")
	float GetCurrentAttackDamage() const;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Player|Combat")
	float GetCurrentFireInterval() const;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Player|Combat")
	float GetPickupRadius() const;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Player|Progression")
	int32 GetUpgradeLevel(EQRUpgradeId UpgradeId) const;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Player|Progression")
	int32 GetExperience() const { return Experience; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Player|Progression")
	int32 GetPlayerLevel() const { return PlayerLevel; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Player|Health")
	UQRHealthComponent* GetHealthComponent() const { return HealthComponent; }

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Player|Feedback")
	FQRCooldownsChangedSignature OnCooldownsChanged;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Player|Feedback")
	FQRProjectileFiredSignature OnProjectileFired;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Player|Feedback")
	FQRRadialPulseHitSignature OnRadialPulseHit;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Player|Progression")
	FQRExperienceChangedSignature OnExperienceChanged;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Player|Progression")
	FQRLevelUpRequestedSignature OnLevelUpRequested;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Player|State")
	FQRPlayerDefeatedSignature OnPlayerDefeated;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Player|State")
	FQRDashFinishedSignature OnDashFinished;

protected:
	/** Collision is deliberately the root so movement sweeps the authoritative body. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UFloatingPawnMovement> Movement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Muzzle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRHealthComponent> HealthComponent;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Visual")
	TSoftObjectPtr<UStaticMesh> PlayerMeshAsset;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Combat")
	TSubclassOf<AQRProjectile> ProjectileClass;

private:
	void ApplyMovement(float DeltaSeconds);
	void UpdateAim(float DeltaSeconds);
	void UpdateDash(float DeltaSeconds);
	void UpdateFiring(float DeltaSeconds);
	void UpdateInvulnerability();
	void FireProjectile();
	void EndDash();
	void ApplyAreaDamage(float Radius, float InDamage, float KnockbackDistance, bool bInterruptWindup);
	void RestorePulseTimeDilation();
	void ResolveVisualMesh();
	void SetPlayerEmissiveStrength(float Strength);
	void HandleDeath(AActor* DeadActor);
	float GetSmokeDamageMultiplier() const;
	static int32 GetUpgradeMaxLevel(EQRUpgradeId UpgradeId);
	static int32 GetExperienceRequirement(int32 InLevel);

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Base Stats")
	float BaseMaxHealth = 1000.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Base Stats")
	float BaseMoveSpeed = 850.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Base Stats")
	float BaseAttackDamage = 18.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Base Stats")
	float BaseFireInterval = 0.20f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Base Stats")
	float ProjectileSpeed = 2400.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Base Stats")
	float ProjectileLifetime = 2.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Base Stats")
	float BaseCritChance = 0.05f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Base Stats")
	float CritMultiplier = 1.75f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Dash")
	float DashDistance = 700.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Dash")
	float DashDuration = 0.16f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Dash")
	float BaseDashCooldown = 1.20f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Dash")
	float DashInvulnerabilityDuration = 0.20f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Pulse")
	float PulseDamage = 25.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Pulse")
	float PulseRadius = 500.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Pulse")
	float BasePulseCooldown = 8.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Player|Health")
	float DamageInvulnerabilityDuration = 0.65f;

	FVector2D MoveInput = FVector2D::ZeroVector;
	FVector LastAimDirection = FVector::ForwardVector;
	FVector DashDirection = FVector::ForwardVector;
	bool bFireHeld = false;
	bool bIsDashing = false;
	bool bPulseDilationActive = false;
	float DashElapsed = 0.0f;
	float FireCooldownRemaining = 0.0f;
	float DashCooldownEndTime = 0.0f;
	float PulseCooldownEndTime = 0.0f;
	float InvulnerabilityEndTime = 0.0f;
	float PreviousBroadcastDashCooldown = -1.0f;
	float PreviousBroadcastPulseCooldown = -1.0f;
	float PulsePreviousTimeDilation = 1.0f;
	float DefaultEmissiveStrength = 1.0f;
	int32 Experience = 0;
	int32 PlayerLevel = 1;
	TMap<EQRUpgradeId, int32> UpgradeLevels;
	FTimerHandle PulseDilationTimer;
};
