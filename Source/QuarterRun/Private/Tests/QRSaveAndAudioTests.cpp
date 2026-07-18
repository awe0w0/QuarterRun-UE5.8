#include "QRUserSaveGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/ScopeExit.h"
#include "Sound/SoundWave.h"
#include "UObject/UObjectGlobals.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQRSaveSettingsAutomationTest,
	"QuarterRun.Core.SaveSettings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQRSaveSettingsAutomationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	// Never touch UQRUserSaveGame::SlotName here: this test may run on a developer
	// workstation that already has real settings in the production slot.
	const FString TemporarySlot = FString::Printf(
		TEXT("QuarterRun_Automation_SaveSettings_%s"),
		*FGuid::NewGuid().ToString(EGuidFormats::Digits));
	constexpr int32 UserIndex = 0;

	if (UGameplayStatics::DoesSaveGameExist(TemporarySlot, UserIndex))
	{
		UGameplayStatics::DeleteGameInSlot(TemporarySlot, UserIndex);
	}

	ON_SCOPE_EXIT
	{
		UGameplayStatics::DeleteGameInSlot(TemporarySlot, UserIndex);
	};

	TestFalse(
		TEXT("The isolated automation slot does not exist before the test"),
		UGameplayStatics::DoesSaveGameExist(TemporarySlot, UserIndex));

	UQRUserSaveGame* SaveObject = Cast<UQRUserSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UQRUserSaveGame::StaticClass()));
	TestNotNull(TEXT("UQRUserSaveGame can be created"), SaveObject);
	if (!SaveObject)
	{
		return false;
	}

	SaveObject->MasterVolume = 0.37f;
	SaveObject->MusicVolume = 0.61f;
	SaveObject->SFXVolume = 0.83f;
	SaveObject->bHasSeenTutorial = true;

	TestTrue(
		TEXT("Settings can be written to the isolated temporary slot"),
		UGameplayStatics::SaveGameToSlot(SaveObject, TemporarySlot, UserIndex));
	TestTrue(
		TEXT("The temporary slot exists after saving"),
		UGameplayStatics::DoesSaveGameExist(TemporarySlot, UserIndex));

	UQRUserSaveGame* Reloaded = Cast<UQRUserSaveGame>(
		UGameplayStatics::LoadGameFromSlot(TemporarySlot, UserIndex));
	TestNotNull(TEXT("Saved settings can be reloaded"), Reloaded);
	if (!Reloaded)
	{
		return false;
	}

	TestTrue(
		TEXT("Master volume survives a save/load round trip"),
		FMath::IsNearlyEqual(Reloaded->MasterVolume, SaveObject->MasterVolume));
	TestTrue(
		TEXT("Music volume survives a save/load round trip"),
		FMath::IsNearlyEqual(Reloaded->MusicVolume, SaveObject->MusicVolume));
	TestTrue(
		TEXT("SFX volume survives a save/load round trip"),
		FMath::IsNearlyEqual(Reloaded->SFXVolume, SaveObject->SFXVolume));
	TestEqual(
		TEXT("Tutorial state survives a save/load round trip"),
		Reloaded->bHasSeenTutorial,
		SaveObject->bHasSeenTutorial);

	TestTrue(
		TEXT("The isolated temporary slot can be deleted"),
		UGameplayStatics::DeleteGameInSlot(TemporarySlot, UserIndex));
	TestFalse(
		TEXT("The isolated temporary slot is absent after cleanup"),
		UGameplayStatics::DoesSaveGameExist(TemporarySlot, UserIndex));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQRAudioStemMetadataAutomationTest,
	"QuarterRun.Core.AudioStemMetadata",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQRAudioStemMetadataAutomationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	const TArray<FString> GameplayStemPaths = {
		TEXT("/Game/Audio/BGM/BGM_Atmos.BGM_Atmos"),
		TEXT("/Game/Audio/BGM/BGM_Drums.BGM_Drums"),
		TEXT("/Game/Audio/BGM/BGM_Pulse.BGM_Pulse"),
		TEXT("/Game/Audio/BGM/BGM_BossLead.BGM_BossLead"),
	};

	constexpr float ExpectedLoopSeconds = 38.4f;
	constexpr float DurationToleranceSeconds = 0.02f;
	constexpr float StemEqualityToleranceSeconds = 0.001f;
	constexpr int32 ExpectedSampleRate = 48000;
	constexpr int32 ExpectedChannelCount = 2;

	float ReferenceDuration = 0.0f;
	for (int32 Index = 0; Index < GameplayStemPaths.Num(); ++Index)
	{
		const FString& AssetPath = GameplayStemPaths[Index];
		USoundWave* Stem = LoadObject<USoundWave>(nullptr, *AssetPath);
		TestNotNull(*FString::Printf(TEXT("Gameplay stem loads: %s"), *AssetPath), Stem);
		if (!Stem)
		{
			continue;
		}

		// USoundWave::GetDuration() intentionally returns the engine's
		// INDEFINITELY_LOOPING_DURATION sentinel when bLooping is true.  The
		// reflected USoundBase::Duration field is the imported clip duration.
		const float Duration = Stem->Duration;
		TestTrue(
			*FString::Printf(TEXT("Gameplay stem is exactly one 16-bar loop: %s"), *AssetPath),
			FMath::IsNearlyEqual(Duration, ExpectedLoopSeconds, DurationToleranceSeconds));
		TestEqual(
			*FString::Printf(TEXT("Gameplay stem import sample rate is 48 kHz: %s"), *AssetPath),
			static_cast<int32>(Stem->GetImportedSampleRate()),
			ExpectedSampleRate);
		TestEqual(
			*FString::Printf(TEXT("Gameplay stem is stereo: %s"), *AssetPath),
			Stem->NumChannels,
			ExpectedChannelCount);
		TestTrue(
			*FString::Printf(TEXT("Gameplay stem loops when played directly: %s"), *AssetPath),
			Stem->bLooping != 0);
		TestTrue(
			*FString::Printf(TEXT("Gameplay stem is playable: %s"), *AssetPath),
			Stem->IsPlayable());

		if (Index == 0)
		{
			ReferenceDuration = Duration;
		}
		else
		{
			TestTrue(
				*FString::Printf(TEXT("Gameplay stem duration matches the Atmos stem: %s"), *AssetPath),
				FMath::IsNearlyEqual(Duration, ReferenceDuration, StemEqualityToleranceSeconds));
		}
	}

	USoundWave* Menu = LoadObject<USoundWave>(
		nullptr, TEXT("/Game/Audio/BGM/BGM_Menu.BGM_Menu"));
	TestNotNull(TEXT("Menu music loads"), Menu);
	if (Menu)
	{
		TestTrue(
			TEXT("Menu music is a 38.4 second loop"),
			FMath::IsNearlyEqual(Menu->Duration, ExpectedLoopSeconds, DurationToleranceSeconds));
		TestTrue(TEXT("Menu music loops"), Menu->bLooping != 0);
	}

	USoundWave* Victory = LoadObject<USoundWave>(
		nullptr, TEXT("/Game/Audio/BGM/BGM_Victory.BGM_Victory"));
	TestNotNull(TEXT("Victory music loads"), Victory);
	if (Victory)
	{
		TestTrue(
			TEXT("Victory music is a 4-6 second one-shot"),
			Victory->Duration >= 4.0f && Victory->Duration <= 6.0f);
		TestFalse(TEXT("Victory music does not loop"), Victory->bLooping != 0);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
