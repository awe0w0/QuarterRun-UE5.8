#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRWarningDecalActor.generated.h"

class UStaticMeshComponent;
DECLARE_MULTICAST_DELEGATE(FOnQRWarningFinished);

UCLASS()
class QUARTERRUN_API AQRWarningDecalActor : public AActor
{
	GENERATED_BODY()

public:
	AQRWarningDecalActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void InitializeWarning(float InRadius, float InDuration);
	FOnQRWarningFinished OnWarningFinished;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> RingMesh;

	float Radius = 500.0f;
	float Duration = 1.0f;
	float Age = 0.0f;
	bool bFinished = false;
};
