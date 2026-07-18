#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "QRTypes.h"

#include "QRGameMode.generated.h"

class AQRHUD;
class AQRBGMDirector;
class AQRBossSentinel;
class AQRPlayerController;
class AQRPlayerPawn;
class AQRWaveDirector;

/** Gameplay flow authority for pause, upgrades, defeat and victory. */
UCLASS()
class QUARTERRUN_API AQRGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AQRGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Flow")
	void HandleVictory();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Flow")
	void HandleDefeat();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Flow")
	void TogglePause();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Flow")
	void SetRunPaused(bool bPaused);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Upgrade")
	void PresentUpgrade(const TArray<EQRUpgradeId>& Choices);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Upgrade")
	void ResolveUpgradeChoice(EQRUpgradeId UpgradeId);

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Flow")
	bool IsRunResolved() const { return bRunResolved; }

private:
	void InitializePlayerFlow();
	TArray<EQRUpgradeId> BuildUpgradeChoices(int32 NewLevel);
	void InitializeRunDirectors();
	void RunSmokeDriver();

	UFUNCTION()
	void HandleControllerPauseChanged(bool bPaused);

	UFUNCTION()
	void HandlePlayerDefeated();

	UFUNCTION()
	void HandlePlayerLevelUp(int32 NewLevel);

	UFUNCTION()
	void HandleWaveStatus(EQRRunState RunState, FName WaveId, int32 RemainingEnemies);

	UFUNCTION()
	void HandleWaveUpgradeRequested(int32 UpgradeNodeIndex);

	UFUNCTION()
	void HandleBossRequested(FVector SpawnLocation);

	UFUNCTION()
	void HandleWaveIntensity(float Intensity);

	UFUNCTION()
	void HandleTutorialHint(FText HintText);

	UFUNCTION()
	void HandleBossPhaseChanged(int32 NewPhase);

	UFUNCTION()
	void HandleBossHealthChanged(float CurrentHealth, float MaximumHealth);

	UFUNCTION()
	void HandleBossVictoryRequested();

	UPROPERTY(Transient)
	TObjectPtr<AQRPlayerPawn> PlayerPawn;

	UPROPERTY(Transient)
	TObjectPtr<AQRPlayerController> PlayerController;

	UPROPERTY(Transient)
	TObjectPtr<AQRHUD> QuarterRunHUD;

	UPROPERTY(Transient)
	TObjectPtr<AQRWaveDirector> WaveDirector;

	UPROPERTY(Transient)
	TObjectPtr<AQRBGMDirector> BGMDirector;

	UPROPERTY(Transient)
	TObjectPtr<AQRBossSentinel> BossSentinel;

	FTimerHandle InitializationTimerHandle;
	FTimerHandle SmokeDriverTimerHandle;
	double SmokeDriverStartTime = 0.0;
	bool bRunPaused = false;
	bool bUpgradeOpen = false;
	bool bRunResolved = false;
	bool bPlayerDelegatesBound = false;
};
