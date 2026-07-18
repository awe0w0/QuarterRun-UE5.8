#include "QRLevelAssembler.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace
{
	UHierarchicalInstancedStaticMeshComponent* MakeHISM(AActor* Owner, USceneComponent* Parent, const TCHAR* Name)
	{
		UHierarchicalInstancedStaticMeshComponent* Component = Owner->CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(Name);
		Component->SetupAttachment(Parent);
		Component->SetMobility(EComponentMobility::Static);
		Component->SetCanEverAffectNavigation(false);
		Component->PrimaryComponentTick.bCanEverTick = false;
		return Component;
	}
}

AQRLevelAssembler::AQRLevelAssembler()
{
	PrimaryActorTick.bCanEverTick = false;
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(SceneRoot);
	SceneRoot->SetMobility(EComponentMobility::Static);
	Floors = MakeHISM(this, SceneRoot, TEXT("Floors"));
	Walls = MakeHISM(this, SceneRoot, TEXT("Walls"));
	Pillars = MakeHISM(this, SceneRoot, TEXT("Pillars"));
	CrystalsAInstances = MakeHISM(this, SceneRoot, TEXT("CrystalsA"));
	CrystalsBInstances = MakeHISM(this, SceneRoot, TEXT("CrystalsB"));
	SpawnGates = MakeHISM(this, SceneRoot, TEXT("SpawnGates"));
	Pedestals = MakeHISM(this, SceneRoot, TEXT("UpgradePedestals"));

	Floors->SetCollisionProfileName(TEXT("BlockAll"));
	Walls->SetCollisionProfileName(TEXT("BlockAll"));
	Pillars->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CrystalsAInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CrystalsBInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpawnGates->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pedestals->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AQRLevelAssembler::BuildLevel()
{
	Floors->ClearInstances();
	Walls->ClearInstances();
	Pillars->ClearInstances();
	CrystalsAInstances->ClearInstances();
	CrystalsBInstances->ClearInstances();
	SpawnGates->ClearInstances();
	Pedestals->ClearInstances();
	SpawnGateLocations.Reset();

	Floors->SetStaticMesh(FloorTileMesh);
	Walls->SetStaticMesh(WallMesh);
	Pillars->SetStaticMesh(PillarMesh);
	CrystalsAInstances->SetStaticMesh(CrystalA);
	CrystalsBInstances->SetStaticMesh(CrystalB);
	SpawnGates->SetStaticMesh(SpawnGateMesh);
	Pedestals->SetStaticMesh(UpgradePedestalMesh);
	if (FloorMaterial) Floors->SetMaterial(0, FloorMaterial);
	if (WallMaterial) Walls->SetMaterial(0, WallMaterial);
	if (CrystalMaterial)
	{
		CrystalsAInstances->SetMaterial(0, CrystalMaterial);
		CrystalsBInstances->SetMaterial(0, CrystalMaterial);
	}

	constexpr float TileSize = 400.0f;
	for (int32 X = -6; X < 6; ++X)
	{
		for (int32 Y = -6; Y < 6; ++Y)
		{
			const FVector Position((static_cast<float>(X) + 0.5f) * TileSize, (static_cast<float>(Y) + 0.5f) * TileSize, -10.0f);
			if (FVector2D(Position.X, Position.Y).Size() <= 2600.0f)
			{
				Floors->AddInstance(FTransform(FRotator::ZeroRotator, Position));
			}
		}
	}

	constexpr float ArenaApothem = 2460.0f;
	constexpr int32 WallSegmentsPerSide = 5;
	for (int32 Side = 0; Side < 8; ++Side)
	{
		const float NormalAngle = static_cast<float>(Side) * 45.0f + 22.5f;
		const FVector2D Normal = FVector2D(1.0f, 0.0f).GetRotated(NormalAngle);
		const FVector2D Tangent(-Normal.Y, Normal.X);
		for (int32 Segment = 0; Segment < WallSegmentsPerSide; ++Segment)
		{
			const float Offset = (static_cast<float>(Segment) - 2.0f) * 380.0f;
			const FVector2D P = Normal * ArenaApothem + Tangent * Offset;
			Walls->AddInstance(FTransform(FRotator(0.0f, NormalAngle + 90.0f, 0.0f), FVector(P.X, P.Y, 90.0f)));
		}
	}

	for (int32 Index = 0; Index < 8; ++Index)
	{
		const float Angle = static_cast<float>(Index) * 45.0f;
		const FVector Position(FMath::Cos(FMath::DegreesToRadians(Angle)) * 2350.0f,
			FMath::Sin(FMath::DegreesToRadians(Angle)) * 2350.0f, 0.0f);
		SpawnGateLocations.Add(Position + FVector(0.0f, 0.0f, 120.0f));
		SpawnGates->AddInstance(FTransform(FRotator(0.0f, Angle + 180.0f, 0.0f), Position));
	}

	for (int32 Index = 0; Index < 12; ++Index)
	{
		const float Angle = static_cast<float>(Index) * 30.0f;
		const FVector Position(FMath::Cos(FMath::DegreesToRadians(Angle)) * 3150.0f,
			FMath::Sin(FMath::DegreesToRadians(Angle)) * 3150.0f, 0.0f);
		Pillars->AddInstance(FTransform(FRotator(0.0f, Angle, 0.0f), Position));
	}

	for (int32 Index = 0; Index < 20; ++Index)
	{
		const float Angle = static_cast<float>(Index) * 18.0f;
		const float Radius = 5450.0f + static_cast<float>((Index * 137) % 650);
		const FVector Position(FMath::Cos(FMath::DegreesToRadians(Angle)) * Radius,
			FMath::Sin(FMath::DegreesToRadians(Angle)) * Radius, 0.0f);
		const float Scale = 0.8f + static_cast<float>((Index * 17) % 45) / 100.0f;
		UHierarchicalInstancedStaticMeshComponent* Target = Index % 2 == 0 ? CrystalsAInstances : CrystalsBInstances;
		Target->AddInstance(FTransform(FRotator(0.0f, Angle * 2.3f, 0.0f), Position, FVector(Scale)));
	}

	Pedestals->AddInstance(FTransform(FRotator::ZeroRotator, FVector(0.0f, -650.0f, 0.0f)));

	Floors->MarkRenderStateDirty();
	Walls->MarkRenderStateDirty();
	Pillars->MarkRenderStateDirty();
	CrystalsAInstances->MarkRenderStateDirty();
	CrystalsBInstances->MarkRenderStateDirty();
	SpawnGates->MarkRenderStateDirty();
	Pedestals->MarkRenderStateDirty();
}
