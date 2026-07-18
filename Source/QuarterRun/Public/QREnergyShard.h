#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "QREnergyShard.generated.h"

class AQRPlayerPawn;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FQREnergyShardCollectedSignature,
	AQRPlayerPawn*, Player,
	int32, ExperienceValue);

/** Lightweight experience pickup with a player-driven magnetic collection radius. */
UCLASS()
class QUARTERRUN_API AQREnergyShard : public AActor
{
	GENERATED_BODY()

public:
	AQREnergyShard();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Called before FinishSpawning when the shard is created by an enemy. */
	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Pickup")
	void InitializeShard(int32 InExperienceValue);

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Pickup")
	int32 GetExperienceValue() const { return ExperienceValue; }

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Pickup")
	FQREnergyShardCollectedSignature OnCollected;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Pickup|Visual")
	TSoftObjectPtr<UStaticMesh> ShardMeshAsset;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "QuarterRun|Pickup", meta = (ClampMin = "1"))
	int32 ExperienceValue = 1;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Pickup", meta = (ClampMin = "1.0"))
	float AttractionSpeed = 1050.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Pickup", meta = (ClampMin = "1.0"))
	float CollectDistance = 72.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Pickup", meta = (ClampMin = "0.0"))
	float MaxLifetime = 20.0f;

private:
	UFUNCTION()
	void HandleOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	void RefreshTargetPlayer();
	void TryCollect(AQRPlayerPawn* Player);
	void ResolveVisualMesh();

	TWeakObjectPtr<AQRPlayerPawn> TargetPlayer;
	FVector RestLocation = FVector::ZeroVector;
	float AgeSeconds = 0.0f;
	float TargetRefreshRemaining = 0.0f;
	bool bCollected = false;
};
