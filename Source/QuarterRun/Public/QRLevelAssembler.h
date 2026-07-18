#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRLevelAssembler.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

UCLASS()
class QUARTERRUN_API AQRLevelAssembler : public AActor
{
	GENERATED_BODY()

public:
	AQRLevelAssembler();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "QuarterRun|Level")
	void BuildLevel();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuarterRun|Assets")
	TObjectPtr<UStaticMesh> FloorTileMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuarterRun|Assets")
	TObjectPtr<UStaticMesh> WallMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuarterRun|Assets")
	TObjectPtr<UStaticMesh> PillarMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuarterRun|Assets")
	TObjectPtr<UStaticMesh> CrystalA;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuarterRun|Assets")
	TObjectPtr<UStaticMesh> CrystalB;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuarterRun|Assets")
	TObjectPtr<UStaticMesh> SpawnGateMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuarterRun|Assets")
	TObjectPtr<UStaticMesh> UpgradePedestalMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuarterRun|Assets")
	TObjectPtr<UMaterialInterface> FloorMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuarterRun|Assets")
	TObjectPtr<UMaterialInterface> WallMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuarterRun|Assets")
	TObjectPtr<UMaterialInterface> CrystalMaterial;

	const TArray<FVector>& GetSpawnGateLocations() const { return SpawnGateLocations; }

private:
	UPROPERTY(VisibleAnywhere, Category = "QuarterRun|Generated")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category = "QuarterRun|Generated")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Floors;

	UPROPERTY(VisibleAnywhere, Category = "QuarterRun|Generated")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Walls;

	UPROPERTY(VisibleAnywhere, Category = "QuarterRun|Generated")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Pillars;

	UPROPERTY(VisibleAnywhere, Category = "QuarterRun|Generated")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> CrystalsAInstances;

	UPROPERTY(VisibleAnywhere, Category = "QuarterRun|Generated")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> CrystalsBInstances;

	UPROPERTY(VisibleAnywhere, Category = "QuarterRun|Generated")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> SpawnGates;

	UPROPERTY(VisibleAnywhere, Category = "QuarterRun|Generated")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Pedestals;

	UPROPERTY(VisibleAnywhere, Category = "QuarterRun|Generated")
	TArray<FVector> SpawnGateLocations;
};
