#include "QRAudioSubsystem.h"

#include "QRBGMDirector.h"
#include "QRGameInstance.h"
#include "Components/AudioComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void UQRAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	RegisterSounds();
}

void UQRAudioSubsystem::Deinitialize()
{
	if (MenuMusicComponent)
	{
		MenuMusicComponent->Stop();
		MenuMusicComponent = nullptr;
	}
	LoadedSounds.Reset();
	Super::Deinitialize();
}

void UQRAudioSubsystem::RegisterSounds()
{
	SoundPaths = {
		{TEXT("BGM_Menu"), FSoftObjectPath(TEXT("/Game/Audio/BGM/BGM_Menu.BGM_Menu"))},
		{TEXT("BGM_Atmos"), FSoftObjectPath(TEXT("/Game/Audio/BGM/BGM_Atmos.BGM_Atmos"))},
		{TEXT("BGM_Drums"), FSoftObjectPath(TEXT("/Game/Audio/BGM/BGM_Drums.BGM_Drums"))},
		{TEXT("BGM_Pulse"), FSoftObjectPath(TEXT("/Game/Audio/BGM/BGM_Pulse.BGM_Pulse"))},
		{TEXT("BGM_BossLead"), FSoftObjectPath(TEXT("/Game/Audio/BGM/BGM_BossLead.BGM_BossLead"))},
		{TEXT("BGM_Victory"), FSoftObjectPath(TEXT("/Game/Audio/BGM/BGM_Victory.BGM_Victory"))},
		{TEXT("UI_Hover"), FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_UI_Hover.SFX_UI_Hover"))},
		{TEXT("UI_Click"), FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_UI_Click.SFX_UI_Click"))},
		{TEXT("Player_Shot"), FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_Player_Shot.SFX_Player_Shot"))},
		{TEXT("Player_Dash"), FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_Player_Dash.SFX_Player_Dash"))},
		{TEXT("Player_Hurt"), FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_Player_Hurt.SFX_Player_Hurt"))},
		{TEXT("Hit"), FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_Hit.SFX_Hit"))},
		{TEXT("Crit"), FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_Crit.SFX_Crit"))},
		{TEXT("Pickup"), FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_Pickup.SFX_Pickup"))},
		{TEXT("Enemy_Shot"), FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_Enemy_Shot.SFX_Enemy_Shot"))},
		{TEXT("Boss_Telegraph"), FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_Boss_Telegraph.SFX_Boss_Telegraph"))},
		{TEXT("Explosion"), FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_Explosion.SFX_Explosion"))},
		{TEXT("Upgrade"), FSoftObjectPath(TEXT("/Game/Audio/SFX/SFX_Upgrade.SFX_Upgrade"))},
	};
}

USoundBase* UQRAudioSubsystem::ResolveSound(const FName SoundId)
{
	if (const TWeakObjectPtr<USoundBase>* Existing = LoadedSounds.Find(SoundId); Existing && Existing->IsValid())
	{
		return Existing->Get();
	}
	const FSoftObjectPath* Path = SoundPaths.Find(SoundId);
	if (!Path) return nullptr;
	USoundBase* Sound = Cast<USoundBase>(Path->TryLoad());
	if (Sound) LoadedSounds.Add(SoundId, Sound);
	return Sound;
}

bool UQRAudioSubsystem::AdmitSFX(const FName SoundId)
{
	if (LastSFXFrame != GFrameCounter)
	{
		LastSFXFrame = GFrameCounter;
		HitSoundsThisFrame = 0;
		GeneralSoundsThisFrame = 0;
	}
	const bool bHit = SoundId == TEXT("Hit") || SoundId == TEXT("Crit");
	if (bHit)
	{
		// Reserve the fourth per-frame hit voice for a critical so an earlier
		// normal-hit burst cannot suppress the higher-priority confirmation.
		const int32 VoiceLimit = SoundId == TEXT("Crit") ? 4 : 3;
		if (HitSoundsThisFrame >= VoiceLimit) return false;
		++HitSoundsThisFrame;
	}
	else
	{
		if (GeneralSoundsThisFrame >= 10) return false;
		++GeneralSoundsThisFrame;
	}
	return true;
}

void UQRAudioSubsystem::PlaySFX2D(const FName SoundId, const float VolumeMultiplier)
{
	if (!AdmitSFX(SoundId)) return;
	if (USoundBase* Sound = ResolveSound(SoundId))
	{
		UGameplayStatics::PlaySound2D(GetGameInstance(), Sound, GetSFXVolume() * FMath::Max(0.0f, VolumeMultiplier));
	}
}

void UQRAudioSubsystem::PlaySFXAtLocation(const FName SoundId, const FVector Location, const float VolumeMultiplier)
{
	if (!AdmitSFX(SoundId)) return;
	if (USoundBase* Sound = ResolveSound(SoundId))
	{
		UGameplayStatics::PlaySoundAtLocation(GetGameInstance(), Sound, Location, GetSFXVolume() * FMath::Max(0.0f, VolumeMultiplier));
	}
}

void UQRAudioSubsystem::PlayMenuMusic()
{
	if (MenuMusicComponent && MenuMusicComponent->IsPlaying()) return;
	if (USoundBase* Sound = ResolveSound(TEXT("BGM_Menu")))
	{
		MenuMusicComponent = UGameplayStatics::SpawnSound2D(GetGameInstance(), Sound, GetMusicVolume(), 1.0f, 0.0f, nullptr, true, true);
		if (MenuMusicComponent)
		{
			MenuMusicComponent->bIsUISound = true;
		}
	}
}

void UQRAudioSubsystem::StopMenuMusic(const float FadeSeconds)
{
	if (MenuMusicComponent)
	{
		MenuMusicComponent->FadeOut(FMath::Max(0.01f, FadeSeconds), 0.0f);
		MenuMusicComponent = nullptr;
	}
}

void UQRAudioSubsystem::RefreshMixVolumes()
{
	if (MenuMusicComponent)
	{
		MenuMusicComponent->SetVolumeMultiplier(GetMusicVolume());
	}

	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World) return;
	for (TActorIterator<AQRBGMDirector> It(World); It; ++It)
	{
		It->RefreshMixVolumes();
	}
}

float UQRAudioSubsystem::GetMusicVolume() const
{
	if (const UQRGameInstance* GI = Cast<UQRGameInstance>(GetGameInstance()))
	{
		return GI->GetMasterVolume() * GI->GetMusicVolume();
	}
	return 0.8f;
}

float UQRAudioSubsystem::GetSFXVolume() const
{
	if (const UQRGameInstance* GI = Cast<UQRGameInstance>(GetGameInstance()))
	{
		return GI->GetMasterVolume() * GI->GetSFXVolume();
	}
	return 0.9f;
}
