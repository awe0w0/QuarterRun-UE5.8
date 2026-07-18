#include "QREnergyShard.h"

#include "QRPlayerPawn.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"

AQREnergyShard::AQREnergyShard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.0f;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(38.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetGenerateOverlapEvents(true);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);

	ShardMeshAsset = TSoftObjectPtr<UStaticMesh>(
		FSoftObjectPath(TEXT("/Game/Meshes/VFX/SM_Energy_Shard.SM_Energy_Shard")));
	Tags.Add(TEXT("QR_EnergyShard"));
}

void AQREnergyShard::BeginPlay()
{
	Super::BeginPlay();
	RestLocation = GetActorLocation();
	ResolveVisualMesh();
	RefreshTargetPlayer();
	Collision->OnComponentBeginOverlap.AddDynamic(this, &AQREnergyShard::HandleOverlap);
	if (MaxLifetime > 0.0f)
	{
		SetLifeSpan(MaxLifetime);
	}
}

void AQREnergyShard::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bCollected)
	{
		return;
	}

	AgeSeconds += DeltaSeconds;
	AddActorLocalRotation(FRotator(0.0f, 120.0f * DeltaSeconds, 0.0f));

	if (!TargetPlayer.IsValid())
	{
		TargetRefreshRemaining -= DeltaSeconds;
		if (TargetRefreshRemaining <= 0.0f)
		{
			RefreshTargetPlayer();
		}
	}

	AQRPlayerPawn* Player = TargetPlayer.Get();
	if (IsValid(Player))
	{
		const FVector PlayerLocation = Player->GetActorLocation();
		const float DistanceSquared = FVector::DistSquared2D(GetActorLocation(), PlayerLocation);
		const float PickupRadius = FMath::Max(Player->GetPickupRadius(), CollectDistance);
		if (DistanceSquared <= FMath::Square(PickupRadius))
		{
			const FVector NewLocation = FMath::VInterpConstantTo(
				GetActorLocation(), PlayerLocation, DeltaSeconds, AttractionSpeed);
			SetActorLocation(NewLocation, false);
			if (FVector::DistSquared(GetActorLocation(), PlayerLocation) <= FMath::Square(CollectDistance))
			{
				TryCollect(Player);
			}
			return;
		}
	}

	FVector BobLocation = RestLocation;
	BobLocation.Z += 14.0f + FMath::Sin(AgeSeconds * 4.0f) * 9.0f;
	SetActorLocation(BobLocation, false);
}

void AQREnergyShard::InitializeShard(const int32 InExperienceValue)
{
	ExperienceValue = FMath::Max(1, InExperienceValue);
}

void AQREnergyShard::HandleOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	const int32 OtherBodyIndex,
	const bool bFromSweep,
	const FHitResult& SweepResult)
{
	TryCollect(Cast<AQRPlayerPawn>(OtherActor));
}

void AQREnergyShard::RefreshTargetPlayer()
{
	TargetRefreshRemaining = 0.5f;
	TargetPlayer = Cast<AQRPlayerPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
}

void AQREnergyShard::TryCollect(AQRPlayerPawn* Player)
{
	if (bCollected || !IsValid(Player))
	{
		return;
	}

	bCollected = true;
	Collision->SetGenerateOverlapEvents(false);
	SetActorEnableCollision(false);
	Player->AddExperience(ExperienceValue);
	OnCollected.Broadcast(Player, ExperienceValue);
	Destroy();
}

void AQREnergyShard::ResolveVisualMesh()
{
	if (!Mesh->GetStaticMesh() && !ShardMeshAsset.IsNull())
	{
		Mesh->SetStaticMesh(ShardMeshAsset.LoadSynchronous());
	}
}
