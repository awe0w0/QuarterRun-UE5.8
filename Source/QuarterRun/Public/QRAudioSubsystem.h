#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QRAudioSubsystem.generated.h"

class UAudioComponent;
class USoundBase;

UCLASS()
class QUARTERRUN_API UQRAudioSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Audio")
	void PlaySFX2D(FName SoundId, float VolumeMultiplier = 1.0f);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Audio")
	void PlaySFXAtLocation(FName SoundId, FVector Location, float VolumeMultiplier = 1.0f);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Audio")
	void PlayMenuMusic();

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Audio")
	void StopMenuMusic(float FadeSeconds = 0.5f);

	/** Re-apply saved master/music values to audio that is already playing. */
	void RefreshMixVolumes();

	USoundBase* ResolveSound(FName SoundId);
	float GetMusicVolume() const;
	float GetSFXVolume() const;

private:
	void RegisterSounds();
	bool AdmitSFX(FName SoundId);

	TMap<FName, FSoftObjectPath> SoundPaths;
	TMap<FName, TWeakObjectPtr<USoundBase>> LoadedSounds;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MenuMusicComponent;

	uint64 LastSFXFrame = MAX_uint64;
	int32 HitSoundsThisFrame = 0;
	int32 GeneralSoundsThisFrame = 0;
};
