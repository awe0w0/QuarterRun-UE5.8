#include "QRDamageNumberActor.h"

#include "Components/TextRenderComponent.h"

AQRDamageNumberActor::AQRDamageNumberActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Text = CreateDefaultSubobject<UTextRenderComponent>(TEXT("DamageText"));
	SetRootComponent(Text);
	Text->SetHorizontalAlignment(EHTA_Center);
	Text->SetVerticalAlignment(EVRTA_TextCenter);
	Text->SetWorldSize(34.0f);
	Text->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AQRDamageNumberActor::InitializeNumber(const float Damage, const bool bCritical)
{
	Text->SetText(FText::FromString(bCritical ? FString::Printf(TEXT("CRIT %.0f"), Damage) : FString::Printf(TEXT("%.0f"), Damage)));
	Text->SetTextRenderColor(bCritical ? FColor(255, 220, 75) : FColor(120, 235, 255));
	Text->SetWorldSize(bCritical ? 46.0f : 34.0f);
}

void AQRDamageNumberActor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	AddActorWorldOffset(FVector(0.0f, 0.0f, 95.0f * DeltaSeconds));
	const float Alpha = FMath::Clamp(Age / Lifetime, 0.0f, 1.0f);
	SetActorScale3D(FVector(FMath::Lerp(1.0f, 0.55f, Alpha)));
	if (Alpha >= 1.0f) Destroy();
}
