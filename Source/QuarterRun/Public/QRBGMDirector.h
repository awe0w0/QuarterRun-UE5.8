#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRBGMDirector.generated.h"

class UAudioComponent;
class UQuartzClockHandle;

UCLASS()
class QUARTERRUN_API AQRBGMDirector : public AActor
{
	GENERATED_BODY()

public:
	AQRBGMDirector();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Audio")
	void StartGameplayMusic();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Audio")
	void SetCombatIntensity(float Intensity);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Audio")
	void SetBossPhase(int32 Phase);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Audio")
	void FadeToVictory();

	/** Refresh current stem gains without restarting or re-quantizing playback. */
	void RefreshMixVolumes();

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Audio")
	bool IsQuartzActive() const { return bQuartzActive; }

private:
	void ConfigureComponent(UAudioComponent* Component, FName SoundId);
	void ApplyLayerVolumes(float FadeSeconds = 0.35f);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UAudioComponent> AtmosComponent;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UAudioComponent> DrumsComponent;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UAudioComponent> PulseComponent;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UAudioComponent> BossLeadComponent;

	UPROPERTY(Transient)
	TObjectPtr<UQuartzClockHandle> QuartzClock;

	float CombatIntensity = 0.0f;
	int32 BossPhase = 0;
	bool bQuartzActive = false;
	bool bStarted = false;
};
