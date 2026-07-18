#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRTypes.h"

#include "QRProjectile.generated.h"

class UProjectileMovementComponent;
class UPrimitiveComponent;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQRProjectileDamageSignature, AActor*, HitActor, FQRDamageResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRProjectileWorldImpactSignature, FVector, ImpactLocation);

/**
 * Shared projectile used by both teams. Damage is always routed through
 * UQRHealthComponent; team tags keep projectiles independent of enemy classes.
 */
UCLASS()
class QUARTERRUN_API AQRProjectile : public AActor
{
	GENERATED_BODY()

public:
	AQRProjectile();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Configures the hit payload. Call immediately after spawning. */
	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Projectile")
	void InitializeProjectile(
		EQRTeam InTeam,
		float InDamage,
		int32 InPierceRemaining,
		bool bInCanCrit,
		int32 InSplitLevel,
		float InCritChance = 0.05f,
		float InCritMultiplier = 1.75f,
		float InSizeMultiplier = 1.0f,
		float InLifetime = 2.0f);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Projectile")
	void Launch(const FVector& WorldDirection, float Speed);

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Projectile")
	EQRTeam GetTeam() const { return Team; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Projectile")
	float GetDamage() const { return Damage; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Projectile")
	int32 GetPierceRemaining() const { return PierceRemaining; }

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Projectile|Feedback")
	FQRProjectileDamageSignature OnDamageApplied;

	/** Feedback/VFX systems can bind this to create the small mesh burst. */
	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Projectile|Feedback")
	FQRProjectileWorldImpactSignature OnWorldImpact;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	/** Optional themed projectile visual. The Engine sphere is used if it has not been imported yet. */
	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Projectile|Visual")
	TSoftObjectPtr<UStaticMesh> ProjectileMeshAsset;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "QuarterRun|Projectile")
	EQRTeam Team = EQRTeam::Neutral;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "QuarterRun|Projectile")
	float Damage = 0.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "QuarterRun|Projectile")
	int32 PierceRemaining = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "QuarterRun|Projectile")
	bool bCanCrit = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "QuarterRun|Projectile")
	int32 SplitLevel = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "QuarterRun|Projectile")
	float CritChance = 0.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "QuarterRun|Projectile")
	float CritMultiplier = 1.75f;

private:
	UFUNCTION()
	void HandleOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandleBlockingHit(
		UPrimitiveComponent* HitComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		FVector NormalImpulse,
		const FHitResult& Hit);

	bool TryApplyDamage(AActor* OtherActor, const FHitResult& Hit);
	void SpawnSplitProjectiles(AActor* HitActor, const FVector& HitLocation);

	bool bSmokeEnemyProjectileRegistered = false;
	void ResolveVisualMesh();
	static EQRTeam ResolveActorTeam(const AActor* Actor);

	TSet<TWeakObjectPtr<AActor>> HitActors;
	float SizeMultiplier = 1.0f;
	float LaunchSpeed = 2400.0f;
};
