#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "QRMainMenuGameMode.generated.h"

class UQRMainMenuWidget;

/** UI-only boot mode. Smoke runs observe the menu, then enter gameplay automatically. */
UCLASS()
class QUARTERRUN_API AQRMainMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AQRMainMenuGameMode();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void StartSmokeRun();

	UPROPERTY(Transient)
	TObjectPtr<UQRMainMenuWidget> MainMenuWidget;

	FTimerHandle SmokeStartTimerHandle;
};
