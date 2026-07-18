#include "QRGameInstance.h"

#include "QRAudioSubsystem.h"
#include "QRUserSaveGame.h"
#include "QuarterRun.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/PlatformMemory.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/PlatformFileManager.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "RenderTimer.h"

namespace
{
	constexpr int32 UserSaveIndex = 0;

	TArray<TSharedPtr<FJsonValue>> StringsToJson(const TArray<FString>& Values)
	{
		TArray<TSharedPtr<FJsonValue>> Result;
		Result.Reserve(Values.Num());
		for (const FString& Value : Values)
		{
			Result.Add(MakeShared<FJsonValueString>(Value));
		}
		return Result;
	}

	TArray<TSharedPtr<FJsonValue>> SortedSetToJson(const TSet<FString>& Values)
	{
		TArray<FString> Sorted = Values.Array();
		Sorted.Sort();
		TArray<TSharedPtr<FJsonValue>> Result;
		Result.Reserve(Sorted.Num());
		for (const FString& Value : Sorted)
		{
			Result.Add(MakeShared<FJsonValueString>(Value));
		}
		return Result;
	}

	TArray<TSharedPtr<FJsonValue>> SortedSetToJson(const TSet<int32>& Values)
	{
		TArray<int32> Sorted = Values.Array();
		Sorted.Sort();
		TArray<TSharedPtr<FJsonValue>> Result;
		Result.Reserve(Sorted.Num());
		for (const int32 Value : Sorted)
		{
			Result.Add(MakeShared<FJsonValueNumber>(static_cast<double>(Value)));
		}
		return Result;
	}

	TArray<TSharedPtr<FJsonValue>> SmokeEventsToJson(const TArray<FQRSmokeEventRecord>& Events)
	{
		TArray<TSharedPtr<FJsonValue>> Result;
		Result.Reserve(Events.Num());
		for (const FQRSmokeEventRecord& Event : Events)
		{
			TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("event"), Event.Event);
			Entry->SetNumberField(TEXT("time_seconds"), Event.TimeSeconds);
			Result.Add(MakeShared<FJsonValueObject>(Entry));
		}
		return Result;
	}

	void SetNullableNumber(const TSharedRef<FJsonObject>& Object, const FString& FieldName, const bool bAvailable, const double Value)
	{
		if (bAvailable)
		{
			Object->SetNumberField(FieldName, Value);
		}
		else
		{
			Object->SetField(FieldName, MakeShared<FJsonValueNull>());
		}
	}
}

void UQRGameInstance::Init()
{
	Super::Init();
	SmokeSessionStartTime = FPlatformTime::Seconds();
	bSmokeTest = FParse::Param(FCommandLine::Get(), TEXT("QRSmokeTest"));
	FParse::Value(FCommandLine::Get(), TEXT("QRSmokeTimeScale="), SmokeTimeScale);
	FParse::Value(FCommandLine::Get(), TEXT("QRSmokeSeed="), SmokeSeed);
	SmokeTimeScale = FMath::Clamp(SmokeTimeScale, 1.0f, 32.0f);
	LoadUserSettings();
	RecordSmokeEvent(TEXT("game_instance_initialized"));
	UE_LOG(LogQuarterRun, Display, TEXT("QuarterRun initialized. Smoke=%s TimeScale=%.2f Seed=%d"),
		bSmokeTest ? TEXT("true") : TEXT("false"), SmokeTimeScale, SmokeSeed);
}

void UQRGameInstance::Shutdown()
{
	if (UserSave)
	{
		UGameplayStatics::SaveGameToSlot(UserSave, UQRUserSaveGame::SlotName, UserSaveIndex);
	}
	Super::Shutdown();
}

void UQRGameInstance::LoadUserSettings()
{
	UserSave = Cast<UQRUserSaveGame>(UGameplayStatics::LoadGameFromSlot(UQRUserSaveGame::SlotName, UserSaveIndex));
	if (!UserSave)
	{
		UserSave = Cast<UQRUserSaveGame>(UGameplayStatics::CreateSaveGameObject(UQRUserSaveGame::StaticClass()));
	}
	if (UserSave)
	{
		MasterVolume = FMath::Clamp(UserSave->MasterVolume, 0.0f, 1.0f);
		MusicVolume = FMath::Clamp(UserSave->MusicVolume, 0.0f, 1.0f);
		SFXVolume = FMath::Clamp(UserSave->SFXVolume, 0.0f, 1.0f);
	}
}

void UQRGameInstance::StartNewRun()
{
	RunStatistics = FQRRunStatistics();
	RunStartTime = FPlatformTime::Seconds();
	SmokeEnemyTypes.Reset();
	SmokeBossPhases.Reset();
	SmokeUpgradesSelected = 0;
	SmokeMaxEnemyCount = 0;
	ResetSmokePerformanceMetrics();
	bSmokeVictorySeen = false;
	bSmokeReturnToMenuSeen = false;
	bSmokeAwaitingFinalMenu = false;
	RecordSmokeEvent(TEXT("run_started"));
	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::OpenLevel(World, TEXT("L_CrystalFoundry"));
	}
}

void UQRGameInstance::RestartRun()
{
	StartNewRun();
}

void UQRGameInstance::ReturnToMainMenu()
{
	RecordSmokeEvent(TEXT("return_to_menu_requested"));
	if (bSmokeTest && bSmokeVictorySeen)
	{
		bSmokeAwaitingFinalMenu = true;
		if (UWorld* World = GetWorld())
		{
			UGameplayStatics::OpenLevel(World, TEXT("L_MainMenu"));
		}
		return;
	}

	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::OpenLevel(World, TEXT("L_MainMenu"));
	}
}

void UQRGameInstance::QuitGame()
{
	if (bSmokeTest)
	{
		WriteSmokeReport(false, {TEXT("Quit requested before smoke test completion")});
	}
	if (UWorld* World = GetWorld())
	{
		UKismetSystemLibrary::QuitGame(World, UGameplayStatics::GetPlayerController(World, 0), EQuitPreference::Quit, false);
	}
}

void UQRGameInstance::CompleteRun(const bool bVictory)
{
	RunStatistics.ElapsedSeconds = RunStartTime > 0.0 ? static_cast<float>(FPlatformTime::Seconds() - RunStartTime) : 0.0f;
	bSmokeVictorySeen = bVictory;
	RecordSmokeEvent(bVictory ? TEXT("victory") : TEXT("defeat"));
}

void UQRGameInstance::RecordKill()
{
	++RunStatistics.Kills;
}

void UQRGameInstance::RecordDamageTaken(const float Amount)
{
	RunStatistics.DamageTaken += FMath::Max(0.0f, Amount);
}

void UQRGameInstance::RecordUpgrade(const FString& UpgradeName)
{
	RunStatistics.SelectedUpgrades.Add(UpgradeName);
	MarkUpgradeSelected();
}

void UQRGameInstance::MarkMenuLoaded()
{
	bSmokeMenuLoaded = true;
	RecordSmokeEvent(TEXT("menu_loaded"));
	if (!bSmokeTest || !bSmokeAwaitingFinalMenu)
	{
		return;
	}
	MarkReturnToMenuSeen();

	TArray<FString> Errors;
	if (!bSmokeGameLevelLoaded) Errors.Add(TEXT("Game level was not observed"));
	if (!SmokeEnemyTypes.Contains(TEXT("Melee")) || !SmokeEnemyTypes.Contains(TEXT("Ranged")) || !SmokeEnemyTypes.Contains(TEXT("Elite")))
	{
		Errors.Add(TEXT("Not all enemy types were observed"));
	}
	if (SmokeUpgradesSelected < 2) Errors.Add(TEXT("Fewer than two upgrades were selected"));
	if (!SmokeBossPhases.Contains(1) || !SmokeBossPhases.Contains(2) || !SmokeBossPhases.Contains(3))
	{
		Errors.Add(TEXT("Not all boss phases were observed"));
	}
	if (!bSmokeVictorySeen) Errors.Add(TEXT("Victory was not observed"));
	if (!bSmokeReturnToMenuSeen) Errors.Add(TEXT("Return to menu was not observed"));
	if (SmokeMaxEnemyCount > 28) Errors.Add(TEXT("Maximum living enemy count exceeded 28"));
	WriteSmokeReport(Errors.IsEmpty(), Errors);
	FGenericPlatformMisc::RequestExit(false);
}
void UQRGameInstance::MarkGameLevelLoaded()
{
	bSmokeGameLevelLoaded = true;
	RecordSmokeEvent(TEXT("game_level_loaded"));
}

void UQRGameInstance::MarkEnemyTypeSeen(const FString& EnemyType)
{
	if (!SmokeEnemyTypes.Contains(EnemyType))
	{
		SmokeEnemyTypes.Add(EnemyType);
		RecordSmokeEvent(FString::Printf(TEXT("enemy_type_seen:%s"), *EnemyType));
	}
}

void UQRGameInstance::MarkUpgradeSelected()
{
	++SmokeUpgradesSelected;
	RecordSmokeEvent(FString::Printf(TEXT("upgrade_selected:%d"), SmokeUpgradesSelected));
}

void UQRGameInstance::MarkBossPhaseSeen(const int32 Phase)
{
	if (!SmokeBossPhases.Contains(Phase))
	{
		SmokeBossPhases.Add(Phase);
		RecordSmokeEvent(FString::Printf(TEXT("boss_phase:%d"), Phase));
	}
}

void UQRGameInstance::MarkReturnToMenuSeen()
{
	bSmokeReturnToMenuSeen = true;
	RecordSmokeEvent(TEXT("return_to_menu_loaded"));
}
void UQRGameInstance::SetObservedEnemyCount(const int32 Count) { SmokeMaxEnemyCount = FMath::Max(SmokeMaxEnemyCount, Count); }

void UQRGameInstance::ResetSmokePerformanceMetrics()
{
	SmokeCurrentEnemyProjectileCount = 0;
	SmokeMaxEnemyProjectileCount = 0;
	SmokeMaxActorCount = 0;
	SmokeViewportWidth = 0;
	SmokeViewportHeight = 0;
	SmokePerformanceFrameIntervals = 0;
	SmokeGameThreadSamples = 0;
	SmokeRenderThreadSamples = 0;
	SmokeLastPerformanceTimestamp = 0.0;
	SmokePerformanceDurationSeconds = 0.0;
	SmokeMinimumInstantaneousFPS = 0.0;
	SmokeGameThreadMillisecondsTotal = 0.0;
	SmokeRenderThreadMillisecondsTotal = 0.0;
	SmokeLastMemorySampleTimestamp = 0.0;
	SmokePeakObservedPhysicalBytes = 0;
	SmokePlatformPeakPhysicalBytes = 0;
}

void UQRGameInstance::CaptureSmokeMemorySample()
{
	const FPlatformMemoryStats Stats = FPlatformMemory::GetStats();
	SmokePeakObservedPhysicalBytes = FMath::Max(SmokePeakObservedPhysicalBytes, Stats.UsedPhysical);
	SmokePlatformPeakPhysicalBytes = FMath::Max(SmokePlatformPeakPhysicalBytes, Stats.PeakUsedPhysical);
}

void UQRGameInstance::RecordSmokePerformanceSample(UWorld* World)
{
	if (!bSmokeTest || !World)
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();
	if (SmokeLastPerformanceTimestamp > 0.0)
	{
		const double FrameSeconds = Now - SmokeLastPerformanceTimestamp;
		if (FrameSeconds > 0.0)
		{
			++SmokePerformanceFrameIntervals;
			SmokePerformanceDurationSeconds += FrameSeconds;
			const double InstantaneousFPS = 1.0 / FrameSeconds;
			SmokeMinimumInstantaneousFPS = SmokeMinimumInstantaneousFPS <= 0.0
				? InstantaneousFPS
				: FMath::Min(SmokeMinimumInstantaneousFPS, InstantaneousFPS);
		}
	}
	SmokeLastPerformanceTimestamp = Now;

	const double GameThreadMilliseconds = FPlatformTime::ToMilliseconds(GGameThreadTime);
	if (GameThreadMilliseconds > 0.0 && FMath::IsFinite(GameThreadMilliseconds))
	{
		SmokeGameThreadMillisecondsTotal += GameThreadMilliseconds;
		++SmokeGameThreadSamples;
	}
	const double RenderThreadMilliseconds = FPlatformTime::ToMilliseconds(GRenderThreadTime);
	if (RenderThreadMilliseconds > 0.0 && FMath::IsFinite(RenderThreadMilliseconds))
	{
		SmokeRenderThreadMillisecondsTotal += RenderThreadMilliseconds;
		++SmokeRenderThreadSamples;
	}

	SmokeMaxActorCount = FMath::Max(SmokeMaxActorCount, World->GetActorCount());
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D ViewportSize = FVector2D::ZeroVector;
		GEngine->GameViewport->GetViewportSize(ViewportSize);
		SmokeViewportWidth = FMath::RoundToInt(ViewportSize.X);
		SmokeViewportHeight = FMath::RoundToInt(ViewportSize.Y);
	}
	if (SmokeLastMemorySampleTimestamp <= 0.0 || Now - SmokeLastMemorySampleTimestamp >= 1.0)
	{
		CaptureSmokeMemorySample();
		SmokeLastMemorySampleTimestamp = Now;
	}
}

void UQRGameInstance::RegisterSmokeEnemyProjectile()
{
	if (!bSmokeTest)
	{
		return;
	}
	++SmokeCurrentEnemyProjectileCount;
	SmokeMaxEnemyProjectileCount = FMath::Max(SmokeMaxEnemyProjectileCount, SmokeCurrentEnemyProjectileCount);
}

void UQRGameInstance::UnregisterSmokeEnemyProjectile()
{
	SmokeCurrentEnemyProjectileCount = FMath::Max(0, SmokeCurrentEnemyProjectileCount - 1);
}

void UQRGameInstance::FailSmokeTest(const FString& Reason)
{
	if (!bSmokeTest)
	{
		return;
	}
	RecordSmokeEvent(FString::Printf(TEXT("failure:%s"), *Reason));
	WriteSmokeReport(false, {Reason});
	FGenericPlatformMisc::RequestExit(false);
}

void UQRGameInstance::RecordSmokeEvent(const FString& Event)
{
	if (!bSmokeTest)
	{
		return;
	}
	const double Elapsed = FMath::Max(0.0, FPlatformTime::Seconds() - SmokeSessionStartTime);
	SmokeEvents.Add({Event, Elapsed});
}

bool UQRGameInstance::WriteSmokeReport(const bool bPassed, const TArray<FString>& Errors)
{
	CaptureSmokeMemorySample();
	const FString ReportDirectory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Reports"));
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	PlatformFile.CreateDirectoryTree(*ReportDirectory);

	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("result"), bPassed ? TEXT("PASS") : TEXT("FAIL"));
	Root->SetBoolField(TEXT("menu_loaded"), bSmokeMenuLoaded);
	Root->SetBoolField(TEXT("game_level_loaded"), bSmokeGameLevelLoaded);
	Root->SetArrayField(TEXT("enemy_types_seen"), SortedSetToJson(SmokeEnemyTypes));
	Root->SetNumberField(TEXT("upgrades_selected"), SmokeUpgradesSelected);
	Root->SetArrayField(TEXT("boss_phases_seen"), SortedSetToJson(SmokeBossPhases));
	Root->SetBoolField(TEXT("victory_seen"), bSmokeVictorySeen);
	Root->SetBoolField(TEXT("return_to_menu_seen"), bSmokeReturnToMenuSeen);
	Root->SetNumberField(TEXT("max_enemy_count"), SmokeMaxEnemyCount);
	Root->SetArrayField(TEXT("errors"), StringsToJson(Errors));
	Root->SetArrayField(TEXT("events"), SmokeEventsToJson(SmokeEvents));

	const double AverageFPS = SmokePerformanceDurationSeconds > 0.0
		? static_cast<double>(SmokePerformanceFrameIntervals) / SmokePerformanceDurationSeconds
		: 0.0;
	const bool bHasGameThread = SmokeGameThreadSamples > 0;
	const bool bHasRenderThread = SmokeRenderThreadSamples > 0;
	const double AverageGameThreadMilliseconds = bHasGameThread
		? SmokeGameThreadMillisecondsTotal / static_cast<double>(SmokeGameThreadSamples)
		: 0.0;
	const double AverageRenderThreadMilliseconds = bHasRenderThread
		? SmokeRenderThreadMillisecondsTotal / static_cast<double>(SmokeRenderThreadSamples)
		: 0.0;
	constexpr double MemoryLimitBytes = 1.5 * 1024.0 * 1024.0 * 1024.0;

	TSharedRef<FJsonObject> Performance = MakeShared<FJsonObject>();
	Performance->SetStringField(TEXT("sample_scope"), TEXT("gameplay_world_only"));
	Performance->SetStringField(TEXT("measurement_source"), TEXT("UE runtime frame and platform counters"));
	Performance->SetNumberField(TEXT("viewport_width"), SmokeViewportWidth);
	Performance->SetNumberField(TEXT("viewport_height"), SmokeViewportHeight);
	Performance->SetNumberField(TEXT("frame_interval_samples"), SmokePerformanceFrameIntervals);
	Performance->SetNumberField(TEXT("duration_seconds"), SmokePerformanceDurationSeconds);
	SetNullableNumber(Performance, TEXT("average_fps"), SmokePerformanceFrameIntervals > 0, AverageFPS);
	SetNullableNumber(Performance, TEXT("minimum_instantaneous_fps"), SmokePerformanceFrameIntervals > 0, SmokeMinimumInstantaneousFPS);
	SetNullableNumber(Performance, TEXT("average_game_thread_ms"), bHasGameThread, AverageGameThreadMilliseconds);
	SetNullableNumber(Performance, TEXT("average_render_thread_ms"), bHasRenderThread, AverageRenderThreadMilliseconds);
	Performance->SetNumberField(TEXT("game_thread_samples"), SmokeGameThreadSamples);
	Performance->SetNumberField(TEXT("render_thread_samples"), SmokeRenderThreadSamples);
	Performance->SetNumberField(TEXT("peak_actor_count"), SmokeMaxActorCount);
	Performance->SetNumberField(TEXT("peak_enemy_count"), SmokeMaxEnemyCount);
	Performance->SetNumberField(TEXT("peak_enemy_projectile_count"), SmokeMaxEnemyProjectileCount);
	Performance->SetNumberField(TEXT("peak_observed_process_memory_bytes"), static_cast<double>(SmokePeakObservedPhysicalBytes));
	Performance->SetNumberField(TEXT("peak_observed_process_memory_mb"), static_cast<double>(SmokePeakObservedPhysicalBytes) / (1024.0 * 1024.0));
	Performance->SetNumberField(TEXT("platform_process_peak_memory_bytes"), static_cast<double>(SmokePlatformPeakPhysicalBytes));

	TSharedRef<FJsonObject> Targets = MakeShared<FJsonObject>();
	Targets->SetStringField(TEXT("average_fps_60"), SmokePerformanceFrameIntervals > 0 ? (AverageFPS >= 60.0 ? TEXT("PASS") : TEXT("FAIL")) : TEXT("UNAVAILABLE"));
	Targets->SetStringField(TEXT("average_game_thread_under_10_ms"), bHasGameThread ? (AverageGameThreadMilliseconds < 10.0 ? TEXT("PASS") : TEXT("FAIL")) : TEXT("UNAVAILABLE"));
	Targets->SetStringField(TEXT("average_render_thread_under_10_ms"), bHasRenderThread ? (AverageRenderThreadMilliseconds < 10.0 ? TEXT("PASS") : TEXT("FAIL")) : TEXT("UNAVAILABLE"));
	Targets->SetStringField(TEXT("peak_actor_count_under_180"), SmokeMaxActorCount < 180 ? TEXT("PASS") : TEXT("FAIL"));
	Targets->SetStringField(TEXT("peak_enemy_count_at_most_32"), SmokeMaxEnemyCount <= 32 ? TEXT("PASS") : TEXT("FAIL"));
	Targets->SetStringField(TEXT("peak_enemy_projectiles_at_most_80"), SmokeMaxEnemyProjectileCount <= 80 ? TEXT("PASS") : TEXT("FAIL"));
	Targets->SetStringField(TEXT("process_memory_under_1_5_gb"), static_cast<double>(SmokePeakObservedPhysicalBytes) < MemoryLimitBytes ? TEXT("PASS") : TEXT("FAIL"));
	Performance->SetObjectField(TEXT("target_results"), Targets);
	Performance->SetArrayField(TEXT("not_measured"), StringsToJson(TArray<FString>{
		TEXT("draw_calls"),
		TEXT("ten_level_restarts"),
		TEXT("thirty_minute_memory_growth")
	}));
	Root->SetObjectField(TEXT("performance"), Performance);

	FString Json;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Json);
	const bool bSerialized = FJsonSerializer::Serialize(Root, Writer);
	const FString ReportPath = FPaths::Combine(ReportDirectory, TEXT("RuntimeSmoke.json"));
	const bool bSaved = bSerialized && FFileHelper::SaveStringToFile(Json, *ReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogQuarterRun, Display, TEXT("Runtime smoke report: %s (%s)"), *ReportPath, bSaved ? TEXT("saved") : TEXT("save failed"));
	return bSaved;
}

void UQRGameInstance::ApplyAndSaveVolumes(const float InMaster, const float InMusic, const float InSFX)
{
	MasterVolume = FMath::Clamp(InMaster, 0.0f, 1.0f);
	MusicVolume = FMath::Clamp(InMusic, 0.0f, 1.0f);
	SFXVolume = FMath::Clamp(InSFX, 0.0f, 1.0f);
	if (UQRAudioSubsystem* Audio = GetSubsystem<UQRAudioSubsystem>())
	{
		Audio->RefreshMixVolumes();
	}
	if (!UserSave)
	{
		UserSave = Cast<UQRUserSaveGame>(UGameplayStatics::CreateSaveGameObject(UQRUserSaveGame::StaticClass()));
	}
	if (UserSave)
	{
		UserSave->MasterVolume = MasterVolume;
		UserSave->MusicVolume = MusicVolume;
		UserSave->SFXVolume = SFXVolume;
		UGameplayStatics::SaveGameToSlot(UserSave, UQRUserSaveGame::SlotName, UserSaveIndex);
	}
}
