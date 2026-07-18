#include "QRWarningDecalActor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

AQRWarningDecalActor::AQRWarningDecalActor()
{
	PrimaryActorTick.bCanEverTick = true;
	RingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarningRing"));
	SetRootComponent(RingMesh);
	RingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RingMesh->SetCanEverAffectNavigation(false);
}

void AQRWarningDecalActor::BeginPlay()
{
	Super::BeginPlay();
	if (!RingMesh->GetStaticMesh()) RingMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/VFX/SM_VFX_Ring.SM_VFX_Ring")));
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Instances/MI_Warning.MI_Warning"))) RingMesh->SetMaterial(0, Material);
}

void AQRWarningDecalActor::InitializeWarning(const float InRadius, const float InDuration)
{
	Radius = FMath::Max(20.0f, InRadius);
	Duration = FMath::Max(0.05f, InDuration);
	Age = 0.0f;
	bFinished = false;
}

void AQRWarningDecalActor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Alpha = FMath::Clamp(Age / Duration, 0.0f, 1.0f);
	const float TargetScale = Radius / 100.0f;
	const float Pulse = 0.92f + FMath::Sin(Age * 20.0f) * 0.08f;
	SetActorScale3D(FVector(FMath::Lerp(0.2f, TargetScale, Alpha) * Pulse, FMath::Lerp(0.2f, TargetScale, Alpha) * Pulse, 1.0f));
	if (Alpha >= 1.0f && !bFinished)
	{
		bFinished = true;
		OnWarningFinished.Broadcast();
		Destroy();
	}
}
