#include "QRBGMDirector.h"

#include "QRAudioSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Quartz/AudioMixerClockHandle.h"
#include "Quartz/QuartzSubsystem.h"
#include "Sound/QuartzQuantizationUtilities.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"

AQRBGMDirector::AQRBGMDirector()
{
	PrimaryActorTick.bCanEverTick = false;
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(SceneRoot);

	auto MakeLayer = [this](const TCHAR* Name)
	{
		UAudioComponent* Component = CreateDefaultSubobject<UAudioComponent>(Name);
		Component->SetupAttachment(SceneRoot);
		Component->bAutoActivate = false;
		Component->bAllowSpatialization = false;
		Component->bIsUISound = true;
		Component->bAutoDestroy = false;
		return Component;
	};
	AtmosComponent = MakeLayer(TEXT("Atmos"));
	DrumsComponent = MakeLayer(TEXT("Drums"));
	PulseComponent = MakeLayer(TEXT("Pulse"));
	BossLeadComponent = MakeLayer(TEXT("BossLead"));
}

void AQRBGMDirector::BeginPlay()
{
	Super::BeginPlay();
	StartGameplayMusic();
}

void AQRBGMDirector::ConfigureComponent(UAudioComponent* Component, const FName SoundId)
{
	if (!Component) return;
	if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
	{
		if (UQRAudioSubsystem* Audio = GI->GetSubsystem<UQRAudioSubsystem>())
		{
			USoundBase* Sound = Audio->ResolveSound(SoundId);
			if (USoundWave* Wave = Cast<USoundWave>(Sound)) Wave->bLooping = true;
			Component->SetSound(Sound);
		}
	}
}

void AQRBGMDirector::StartGameplayMusic()
{
	if (bStarted || !GetWorld()) return;
	bStarted = true;
	if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
	{
		if (UQRAudioSubsystem* Audio = GI->GetSubsystem<UQRAudioSubsystem>()) Audio->StopMenuMusic(0.45f);
	}

	ConfigureComponent(AtmosComponent, TEXT("BGM_Atmos"));
	ConfigureComponent(DrumsComponent, TEXT("BGM_Drums"));
	ConfigureComponent(PulseComponent, TEXT("BGM_Pulse"));
	ConfigureComponent(BossLeadComponent, TEXT("BGM_BossLead"));

	UQuartzSubsystem* Quartz = GetWorld()->GetSubsystem<UQuartzSubsystem>();
	if (Quartz && AtmosComponent->Sound && DrumsComponent->Sound && PulseComponent->Sound && BossLeadComponent->Sound)
	{
		FQuartzClockSettings Settings;
		Settings.TimeSignature.NumBeats = 4;
		Settings.TimeSignature.BeatType = EQuartzTimeSignatureQuantization::QuarterNote;
		UQuartzClockHandle* ClockHandle = Quartz->CreateNewClock(this, TEXT("QuarterRunGameplayClock"), Settings, true, true);
		if (ClockHandle)
		{
			FOnQuartzCommandEventBP EmptyDelegate;
			FQuartzQuantizationBoundary Immediate(EQuartzCommandQuantization::None);
			ClockHandle->SetBeatsPerMinute(this, Immediate, EmptyDelegate, ClockHandle, 100.0f);
			FQuartzQuantizationBoundary BarBoundary(EQuartzCommandQuantization::Bar, 1.0f);
			BarBoundary.bFireOnClockStart = true;
			AtmosComponent->PlayQuantized(this, ClockHandle, BarBoundary, EmptyDelegate);
			DrumsComponent->PlayQuantized(this, ClockHandle, BarBoundary, EmptyDelegate);
			PulseComponent->PlayQuantized(this, ClockHandle, BarBoundary, EmptyDelegate);
			BossLeadComponent->PlayQuantized(this, ClockHandle, BarBoundary, EmptyDelegate);
			ClockHandle->StartClock(this, ClockHandle);
			QuartzClock = ClockHandle;
			bQuartzActive = true;
		}
	}

	if (!bQuartzActive)
	{
		AtmosComponent->Play();
		DrumsComponent->Play();
		PulseComponent->Play();
		BossLeadComponent->Play();
	}
	ApplyLayerVolumes(0.05f);
}

void AQRBGMDirector::SetCombatIntensity(const float Intensity)
{
	CombatIntensity = FMath::Clamp(Intensity, 0.0f, 1.0f);
	ApplyLayerVolumes();
}

void AQRBGMDirector::SetBossPhase(const int32 Phase)
{
	BossPhase = FMath::Clamp(Phase, 0, 3);
	ApplyLayerVolumes(0.5f);
}

void AQRBGMDirector::ApplyLayerVolumes(const float FadeSeconds)
{
	float MusicVolume = 0.8f;
	if (const UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
	{
		if (const UQRAudioSubsystem* Audio = GI->GetSubsystem<UQRAudioSubsystem>()) MusicVolume = Audio->GetMusicVolume();
	}
	const float Drums = FMath::Clamp(CombatIntensity * 1.25f, 0.0f, 1.0f);
	const float Pulse = FMath::Clamp((CombatIntensity - 0.35f) * 1.55f + (BossPhase >= 2 ? 0.65f : 0.0f), 0.0f, 1.0f);
	// The BossLead stem is specified for both phases 2 and 3: introduce it in
	// phase 2, then bring it fully forward for the final phase.
	const float Lead = BossPhase >= 3 ? 1.0f : (BossPhase >= 2 ? 0.65f : 0.0f);
	AtmosComponent->AdjustVolume(FadeSeconds, MusicVolume);
	DrumsComponent->AdjustVolume(FadeSeconds, MusicVolume * Drums);
	PulseComponent->AdjustVolume(FadeSeconds, MusicVolume * Pulse);
	BossLeadComponent->AdjustVolume(FadeSeconds, MusicVolume * Lead);
}

void AQRBGMDirector::FadeToVictory()
{
	DrumsComponent->AdjustVolume(0.8f, 0.0f);
	PulseComponent->AdjustVolume(0.8f, 0.0f);
	BossLeadComponent->AdjustVolume(0.8f, 0.0f);
	AtmosComponent->AdjustVolume(1.5f, 0.0f);
	if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
	{
		if (UQRAudioSubsystem* Audio = GI->GetSubsystem<UQRAudioSubsystem>()) Audio->PlaySFX2D(TEXT("BGM_Victory"), 1.0f);
	}
}

void AQRBGMDirector::RefreshMixVolumes()
{
	if (bStarted)
	{
		ApplyLayerVolumes(0.05f);
	}
}

void AQRBGMDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (QuartzClock)
	{
		UQuartzClockHandle* ClockHandle = QuartzClock.Get();
		ClockHandle->StopClock(this, true, ClockHandle);
		QuartzClock = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}
