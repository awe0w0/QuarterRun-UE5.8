#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRTypes.h"
#include "QRMeshBurstActor.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class QUARTERRUN_API AQRMeshBurstActor : public AActor
{
	GENERATED_BODY()

public:
	AQRMeshBurstActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void InitializeBurst(EQRTeam SourceTeam, int32 PieceCount = 8, float InLifetime = 0.5f);

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UInstancedStaticMeshComponent> Instances;

	TArray<FVector> Velocities;
	TArray<FVector> AngularVelocities;
	TArray<FTransform> PieceTransforms;
	float Age = 0.0f;
	float Lifetime = 0.5f;
	bool bInitialized = false;
};
