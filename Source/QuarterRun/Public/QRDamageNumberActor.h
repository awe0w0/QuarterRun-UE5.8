#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRDamageNumberActor.generated.h"

class UTextRenderComponent;

UCLASS()
class QUARTERRUN_API AQRDamageNumberActor : public AActor
{
	GENERATED_BODY()

public:
	AQRDamageNumberActor();
	virtual void Tick(float DeltaSeconds) override;
	void InitializeNumber(float Damage, bool bCritical);

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> Text;

	float Age = 0.0f;
	float Lifetime = 0.72f;
};
