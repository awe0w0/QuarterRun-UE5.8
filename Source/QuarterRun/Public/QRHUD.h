#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "QRTypes.h"

#include "QRHUD.generated.h"

class AQRPlayerPawn;
class UQRPauseWidget;
class UQRResultWidget;
class UQRHUDWidget;
class UQRUpgradeWidget;

/** Owns every in-run native widget and guarantees at most one instance of each modal. */
UCLASS()
class QUARTERRUN_API AQRHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void BindToPlayer(AQRPlayerPawn* PlayerPawn);
	void SetWaveStatus(const FText& Segment, int32 WaveIndex, int32 RemainingEnemies);
	void SetBossHealth(const FText& BossName, float Current, float Maximum, bool bVisible = true);
	void ShowHint(const FText& Hint, float Duration = 3.0f);
	void ShowUpgradeSelection(const TArray<EQRUpgradeId>& Choices);
	void HideUpgradeSelection();
	void ShowPauseMenu(bool bShow);
	void ShowResult(bool bVictory, float ElapsedSeconds, int32 Kills, float DamageTaken,
		const TArray<FString>& Upgrades);

private:
	void CreateBaseHUD();

	UFUNCTION()
	void HandleCooldownsChanged(float DashRemaining, float PulseRemaining);

	UFUNCTION()
	void HandleExperienceChanged(int32 Experience, int32 Level);

	UFUNCTION()
	void HandleUpgradeChosen(EQRUpgradeId UpgradeId);

	void HandleHealthChanged(float Current, float Maximum);

	UPROPERTY(Transient)
	TObjectPtr<UQRHUDWidget> HUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UQRUpgradeWidget> UpgradeWidget;

	UPROPERTY(Transient)
	TObjectPtr<UQRPauseWidget> PauseWidget;

	UPROPERTY(Transient)
	TObjectPtr<UQRResultWidget> ResultWidget;

	TWeakObjectPtr<AQRPlayerPawn> BoundPlayer;
};
