#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "QRUserSaveGame.generated.h"

UCLASS()
class QUARTERRUN_API UQRUserSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static const FString SlotName;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "QuarterRun|Settings")
	float MasterVolume = 1.0f;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "QuarterRun|Settings")
	float MusicVolume = 0.8f;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "QuarterRun|Settings")
	float SFXVolume = 0.9f;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "QuarterRun|Settings")
	bool bHasSeenTutorial = false;
};
