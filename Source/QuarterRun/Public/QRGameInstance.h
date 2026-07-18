#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "QRGameInstance.generated.h"

class UQRUserSaveGame;
class UWorld;

struct FQRSmokeEventRecord
{
	FString Event;
	double TimeSeconds = 0.0;
};

USTRUCT(BlueprintType)
struct FQRRunStatistics
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	float ElapsedSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	int32 Kills = 0;

	UPROPERTY(BlueprintReadOnly)
	float DamageTaken = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	TArray<FString> SelectedUpgrades;
};

UCLASS()
class QUARTERRUN_API UQRGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Flow")
	void StartNewRun();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Flow")
	void RestartRun();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Flow")
	void ReturnToMainMenu();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Flow")
	void QuitGame();

	void CompleteRun(bool bVictory);
	void RecordKill();
	void RecordDamageTaken(float Amount);
	void RecordUpgrade(const FString& UpgradeName);

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Smoke")
	bool IsSmokeTest() const { return bSmokeTest; }
	bool IsSmokeReturningToMenu() const { return bSmokeAwaitingFinalMenu; }

	float GetSmokeTimeScale() const { return SmokeTimeScale; }
	int32 GetSmokeSeed() const { return SmokeSeed; }
	const FQRRunStatistics& GetRunStatistics() const { return RunStatistics; }

	void MarkMenuLoaded();
	void MarkGameLevelLoaded();
	void MarkEnemyTypeSeen(const FString& EnemyType);
	void MarkUpgradeSelected();
	void MarkBossPhaseSeen(int32 Phase);
	void MarkReturnToMenuSeen();
	void SetObservedEnemyCount(int32 Count);
	void RecordSmokePerformanceSample(UWorld* World);
	void RegisterSmokeEnemyProjectile();
	void UnregisterSmokeEnemyProjectile();
	void FailSmokeTest(const FString& Reason);
	bool WriteSmokeReport(bool bPassed, const TArray<FString>& Errors = {});

	float GetMasterVolume() const { return MasterVolume; }
	float GetMusicVolume() const { return MusicVolume; }
	float GetSFXVolume() const { return SFXVolume; }
	void ApplyAndSaveVolumes(float InMaster, float InMusic, float InSFX);

private:
	void LoadUserSettings();
	void RecordSmokeEvent(const FString& Event);
	void ResetSmokePerformanceMetrics();
	void CaptureSmokeMemorySample();

	UPROPERTY(Transient)
	TObjectPtr<UQRUserSaveGame> UserSave;

	UPROPERTY(VisibleAnywhere, Category = "QuarterRun|Run")
	FQRRunStatistics RunStatistics;

	bool bSmokeTest = false;
	float SmokeTimeScale = 8.0f;
	int32 SmokeSeed = 1337;
	double RunStartTime = 0.0;
	float MasterVolume = 1.0f;
	float MusicVolume = 0.8f;
	float SFXVolume = 0.9f;

	bool bSmokeMenuLoaded = false;
	bool bSmokeGameLevelLoaded = false;
	bool bSmokeVictorySeen = false;
	bool bSmokeReturnToMenuSeen = false;
	bool bSmokeAwaitingFinalMenu = false;
	int32 SmokeUpgradesSelected = 0;
	int32 SmokeMaxEnemyCount = 0;
	int32 SmokeCurrentEnemyProjectileCount = 0;
	int32 SmokeMaxEnemyProjectileCount = 0;
	int32 SmokeMaxActorCount = 0;
	int32 SmokeViewportWidth = 0;
	int32 SmokeViewportHeight = 0;
	int32 SmokePerformanceFrameIntervals = 0;
	int32 SmokeGameThreadSamples = 0;
	int32 SmokeRenderThreadSamples = 0;
	double SmokeLastPerformanceTimestamp = 0.0;
	double SmokePerformanceDurationSeconds = 0.0;
	double SmokeMinimumInstantaneousFPS = 0.0;
	double SmokeGameThreadMillisecondsTotal = 0.0;
	double SmokeRenderThreadMillisecondsTotal = 0.0;
	double SmokeLastMemorySampleTimestamp = 0.0;
	uint64 SmokePeakObservedPhysicalBytes = 0;
	uint64 SmokePlatformPeakPhysicalBytes = 0;
	TSet<FString> SmokeEnemyTypes;
	TSet<int32> SmokeBossPhases;
	TArray<FQRSmokeEventRecord> SmokeEvents;
	double SmokeSessionStartTime = 0.0;
};
