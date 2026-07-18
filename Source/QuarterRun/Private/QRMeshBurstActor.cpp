#include "QRMeshBurstActor.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"

AQRMeshBurstActor::AQRMeshBurstActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Instances = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Shards"));
	SetRootComponent(Instances);
	Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Instances->SetCanEverAffectNavigation(false);
	SetActorEnableCollision(false);
}

void AQRMeshBurstActor::BeginPlay()
{
	Super::BeginPlay();
	if (!Instances->GetStaticMesh())
	{
		Instances->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/VFX/SM_VFX_Shard.SM_VFX_Shard")));
	}
	if (!bInitialized) InitializeBurst(EQRTeam::Neutral, 8, 0.5f);
}

void AQRMeshBurstActor::InitializeBurst(const EQRTeam SourceTeam, const int32 PieceCount, const float InLifetime)
{
	bInitialized = true;
	Age = 0.0f;
	Lifetime = FMath::Clamp(InLifetime, 0.35f, 0.6f);
	Instances->ClearInstances();
	Velocities.Reset();
	AngularVelocities.Reset();
	PieceTransforms.Reset();

	const TCHAR* MaterialPath = SourceTeam == EQRTeam::Enemy
		? TEXT("/Game/Materials/Instances/MI_VFX_Enemy.MI_VFX_Enemy")
		: TEXT("/Game/Materials/Instances/MI_VFX_Player.MI_VFX_Player");
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, MaterialPath)) Instances->SetMaterial(0, Material);

	FRandomStream Random(GetUniqueID());
	const int32 Count = FMath::Clamp(PieceCount, 6, 12);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FVector Direction(Random.FRandRange(-1.0f, 1.0f), Random.FRandRange(-1.0f, 1.0f), Random.FRandRange(0.25f, 1.0f));
		Direction.Normalize();
		const float Scale = Random.FRandRange(0.55f, 1.25f);
		FTransform Transform(Random.VRand().Rotation(), FVector::ZeroVector, FVector(Scale));
		PieceTransforms.Add(Transform);
		Velocities.Add(Direction * Random.FRandRange(320.0f, 760.0f));
		AngularVelocities.Add(FVector(Random.FRandRange(-360.0f, 360.0f), Random.FRandRange(-360.0f, 360.0f), Random.FRandRange(-360.0f, 360.0f)));
		Instances->AddInstance(Transform);
	}
}

void AQRMeshBurstActor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Alpha = FMath::Clamp(Age / Lifetime, 0.0f, 1.0f);
	for (int32 Index = 0; Index < PieceTransforms.Num(); ++Index)
	{
		FTransform& Transform = PieceTransforms[Index];
		Velocities[Index].Z -= 900.0f * DeltaSeconds;
		Transform.AddToTranslation(Velocities[Index] * DeltaSeconds);
		const FRotator DeltaRotation = FRotator::MakeFromEuler(AngularVelocities[Index] * DeltaSeconds);
		Transform.ConcatenateRotation(DeltaRotation.Quaternion());
		const float Scale = FMath::Max(0.01f, 1.0f - Alpha);
		Transform.SetScale3D(FVector(Scale));
		Instances->UpdateInstanceTransform(Index, Transform, false, true, true);
	}
	if (Alpha >= 1.0f) Destroy();
}
