#include "QRGameMode.h"

#include "QRGameInstance.h"
#include "QRHUD.h"
#include "QRAudioSubsystem.h"
#include "QRBGMDirector.h"
#include "QRBossSentinel.h"
#include "QREnemyBase.h"
#include "QRHealthComponent.h"
#include "QRPlayerController.h"
#include "QRPlayerPawn.h"
#include "QRUpgradeSubsystem.h"
#include "QRWaveDirector.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AQRGameMode::AQRGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AQRPlayerPawn::StaticClass();
	PlayerControllerClass = AQRPlayerController::StaticClass();
	HUDClass = AQRHUD::StaticClass();
}

void AQRGameMode::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>(); GameInstance && GameInstance->IsSmokeTest())
	{
		GameInstance->RecordSmokePerformanceSample(GetWorld());
	}
}

void AQRGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
	{
		GameInstance->MarkGameLevelLoaded();
		if (UQRAudioSubsystem* Audio = GameInstance->GetSubsystem<UQRAudioSubsystem>())
		{
			Audio->StopMenuMusic(0.25f);
		}
		if (UQRUpgradeSubsystem* Upgrades = GameInstance->GetSubsystem<UQRUpgradeSubsystem>())
		{
			Upgrades->ResetRun();
		}
	}
	InitializeRunDirectors();
	InitializePlayerFlow();
	if (!bPlayerDelegatesBound)
	{
		GetWorldTimerManager().SetTimer(InitializationTimerHandle, this, &AQRGameMode::InitializePlayerFlow, 0.1f, true);
	}
	if (const UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>(); GameInstance && GameInstance->IsSmokeTest())
	{
		SmokeDriverStartTime = FPlatformTime::Seconds();
		GetWorldTimerManager().SetTimer(SmokeDriverTimerHandle, this, &AQRGameMode::RunSmokeDriver, 0.08f, true);
	}
}

void AQRGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(InitializationTimerHandle);
	GetWorldTimerManager().ClearTimer(SmokeDriverTimerHandle);
	if (PlayerController)
	{
		PlayerController->OnPauseChanged.RemoveDynamic(this, &AQRGameMode::HandleControllerPauseChanged);
	}
	if (PlayerPawn)
	{
		PlayerPawn->OnPlayerDefeated.RemoveDynamic(this, &AQRGameMode::HandlePlayerDefeated);
		PlayerPawn->OnLevelUpRequested.RemoveDynamic(this, &AQRGameMode::HandlePlayerLevelUp);
	}
	if (WaveDirector)
	{
		WaveDirector->OnWaveStatusChanged.RemoveDynamic(this, &AQRGameMode::HandleWaveStatus);
		WaveDirector->OnUpgradeRequested.RemoveDynamic(this, &AQRGameMode::HandleWaveUpgradeRequested);
		WaveDirector->OnBossRequested.RemoveDynamic(this, &AQRGameMode::HandleBossRequested);
		WaveDirector->OnIntensityRequested.RemoveDynamic(this, &AQRGameMode::HandleWaveIntensity);
		WaveDirector->OnTutorialHint.RemoveDynamic(this, &AQRGameMode::HandleTutorialHint);
	}
	if (BossSentinel)
	{
		BossSentinel->OnPhaseChanged.RemoveDynamic(this, &AQRGameMode::HandleBossPhaseChanged);
		BossSentinel->OnBossHealthChanged.RemoveDynamic(this, &AQRGameMode::HandleBossHealthChanged);
		BossSentinel->OnVictoryRequested.RemoveDynamic(this, &AQRGameMode::HandleBossVictoryRequested);
	}
	if (GetWorld() && UGameplayStatics::IsGamePaused(GetWorld()))
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
	}
	Super::EndPlay(EndPlayReason);
}

void AQRGameMode::InitializePlayerFlow()
{
	APlayerController* BaseController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	PlayerController = Cast<AQRPlayerController>(BaseController);
	PlayerPawn = BaseController ? Cast<AQRPlayerPawn>(BaseController->GetPawn()) : nullptr;
	QuarterRunHUD = BaseController ? Cast<AQRHUD>(BaseController->GetHUD()) : nullptr;
	if (!PlayerController || !PlayerPawn || !QuarterRunHUD)
	{
		return;
	}
	QuarterRunHUD->BindToPlayer(PlayerPawn);
	if (!bPlayerDelegatesBound)
	{
		PlayerController->OnPauseChanged.AddUniqueDynamic(this, &AQRGameMode::HandleControllerPauseChanged);
		PlayerPawn->OnPlayerDefeated.AddUniqueDynamic(this, &AQRGameMode::HandlePlayerDefeated);
		PlayerPawn->OnLevelUpRequested.AddUniqueDynamic(this, &AQRGameMode::HandlePlayerLevelUp);
		bPlayerDelegatesBound = true;
	}
	PlayerController->SetGameplayInputEnabled(true);
	PlayerController->SetUIInputMode(false);
	GetWorldTimerManager().ClearTimer(InitializationTimerHandle);
	QuarterRunHUD->ShowHint(NSLOCTEXT("QuarterRun", "RunStartHint", "移动、瞄准并击穿铸造厂  /  MOVE • AIM • SURVIVE"), 4.0f);
}

void AQRGameMode::HandleVictory()
{
	if (bRunResolved)
	{
		return;
	}
	bRunResolved = true;
	bUpgradeOpen = false;
	bRunPaused = false;
	if (QuarterRunHUD)
	{
		QuarterRunHUD->HideUpgradeSelection();
		QuarterRunHUD->ShowPauseMenu(false);
	}
	if (PlayerController)
	{
		PlayerController->ReleaseGameplayInput();
		PlayerController->SetGameplayInputEnabled(false);
		PlayerController->SetUIInputMode(true);
	}
	UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>();
	if (GameInstance)
	{
		GameInstance->CompleteRun(true);
		if (GameInstance->IsSmokeTest())
		{
			GameInstance->ReturnToMainMenu();
			return;
		}
	}
	UGameplayStatics::SetGamePaused(this, true);
	if (QuarterRunHUD && GameInstance)
	{
		const FQRRunStatistics& Stats = GameInstance->GetRunStatistics();
		QuarterRunHUD->ShowResult(true, Stats.ElapsedSeconds, Stats.Kills, Stats.DamageTaken, Stats.SelectedUpgrades);
	}
}

void AQRGameMode::HandleDefeat()
{
	if (bRunResolved)
	{
		return;
	}
	bRunResolved = true;
	bUpgradeOpen = false;
	bRunPaused = false;
	if (QuarterRunHUD)
	{
		QuarterRunHUD->HideUpgradeSelection();
		QuarterRunHUD->ShowPauseMenu(false);
	}
	if (PlayerController)
	{
		PlayerController->ReleaseGameplayInput();
		PlayerController->SetGameplayInputEnabled(false);
		PlayerController->SetUIInputMode(true);
	}
	UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>();
	if (GameInstance)
	{
		GameInstance->CompleteRun(false);
		if (GameInstance->IsSmokeTest())
		{
			GameInstance->WriteSmokeReport(false, {TEXT("Player was defeated during runtime smoke")});
			FGenericPlatformMisc::RequestExit(false);
			return;
		}
	}
	UGameplayStatics::SetGamePaused(this, true);
	if (QuarterRunHUD && GameInstance)
	{
		const FQRRunStatistics& Stats = GameInstance->GetRunStatistics();
		QuarterRunHUD->ShowResult(false, Stats.ElapsedSeconds, Stats.Kills, Stats.DamageTaken, Stats.SelectedUpgrades);
	}
}

void AQRGameMode::TogglePause()
{
	SetRunPaused(!bRunPaused);
}

void AQRGameMode::SetRunPaused(const bool bPaused)
{
	if (bRunResolved || bUpgradeOpen || bRunPaused == bPaused)
	{
		return;
	}
	bRunPaused = bPaused;
	if (PlayerController)
	{
		PlayerController->ReleaseGameplayInput();
		PlayerController->SetGameplayInputEnabled(!bPaused);
		PlayerController->SetUIInputMode(bPaused);
	}
	if (QuarterRunHUD)
	{
		QuarterRunHUD->ShowPauseMenu(bPaused);
	}
	UGameplayStatics::SetGamePaused(this, bPaused);
}

void AQRGameMode::PresentUpgrade(const TArray<EQRUpgradeId>& Choices)
{
	if (bRunResolved || bUpgradeOpen || Choices.IsEmpty())
	{
		return;
	}
	bUpgradeOpen = true;
	if (PlayerController)
	{
		PlayerController->ReleaseGameplayInput();
		PlayerController->SetGameplayInputEnabled(false);
		PlayerController->SetUIInputMode(true);
	}
	if (QuarterRunHUD)
	{
		QuarterRunHUD->ShowUpgradeSelection(Choices);
	}
	UGameplayStatics::SetGamePaused(this, true);
}

void AQRGameMode::ResolveUpgradeChoice(const EQRUpgradeId UpgradeId)
{
	if (!bUpgradeOpen || bRunResolved)
	{
		return;
	}
	bUpgradeOpen = false;
	if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
	{
		if (UQRUpgradeSubsystem* Upgrades = GameInstance->GetSubsystem<UQRUpgradeSubsystem>())
		{
			if (Upgrades->ApplyUpgrade(UpgradeId, PlayerPawn))
			{
				if (UQRAudioSubsystem* Audio = GameInstance->GetSubsystem<UQRAudioSubsystem>()) Audio->PlaySFX2D(TEXT("Upgrade"));
			}
		}
	}
	UGameplayStatics::SetGamePaused(this, false);
	if (PlayerController)
	{
		PlayerController->SetUIInputMode(false);
		PlayerController->SetGameplayInputEnabled(true);
	}
	if (WaveDirector)
	{
		WaveDirector->NotifyUpgradeSelectionComplete();
	}
}

TArray<EQRUpgradeId> AQRGameMode::BuildUpgradeChoices(const int32 NewLevel)
{
	UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>();
	UQRUpgradeSubsystem* Upgrades = GameInstance ? GameInstance->GetSubsystem<UQRUpgradeSubsystem>() : nullptr;
	if (!Upgrades)
	{
		return {};
	}
	if (GameInstance->IsSmokeTest())
	{
		return Upgrades->DrawChoicesWithSeed(3, GameInstance->GetSmokeSeed() + NewLevel * 7919);
	}
	return Upgrades->DrawChoices(3);
}

void AQRGameMode::HandleControllerPauseChanged(const bool bPaused)
{
	SetRunPaused(bPaused);
}

void AQRGameMode::HandlePlayerDefeated()
{
	if (WaveDirector) WaveDirector->NotifyPlayerDefeated();
	if (BossSentinel) BossSentinel->StopForPlayerDefeat();
	HandleDefeat();
}

void AQRGameMode::HandlePlayerLevelUp(const int32 NewLevel)
{
	PresentUpgrade(BuildUpgradeChoices(NewLevel));
}

void AQRGameMode::InitializeRunDirectors()
{
	if (!GetWorld()) return;
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	BGMDirector = GetWorld()->SpawnActor<AQRBGMDirector>(AQRBGMDirector::StaticClass(), FTransform::Identity, Parameters);
	WaveDirector = GetWorld()->SpawnActor<AQRWaveDirector>(AQRWaveDirector::StaticClass(), FTransform::Identity, Parameters);
	if (WaveDirector)
	{
		WaveDirector->OnWaveStatusChanged.AddUniqueDynamic(this, &AQRGameMode::HandleWaveStatus);
		WaveDirector->OnUpgradeRequested.AddUniqueDynamic(this, &AQRGameMode::HandleWaveUpgradeRequested);
		WaveDirector->OnBossRequested.AddUniqueDynamic(this, &AQRGameMode::HandleBossRequested);
		WaveDirector->OnIntensityRequested.AddUniqueDynamic(this, &AQRGameMode::HandleWaveIntensity);
		WaveDirector->OnTutorialHint.AddUniqueDynamic(this, &AQRGameMode::HandleTutorialHint);
	}
}

void AQRGameMode::RunSmokeDriver()
{
	if (bRunResolved)
	{
		return;
	}

	UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>();
	if (!GameInstance || !GameInstance->IsSmokeTest())
	{
		return;
	}
	const double ElapsedRealSeconds = FPlatformTime::Seconds() - SmokeDriverStartTime;
	if (ElapsedRealSeconds >= 170.0)
	{
		GameInstance->FailSmokeTest(TEXT("Runtime smoke exceeded the in-process 170 second watchdog"));
		return;
	}

	if (!WaveDirector)
	{
		if (ElapsedRealSeconds >= 5.0)
		{
			GameInstance->FailSmokeTest(TEXT("Wave director was not created"));
		}
		return;
	}
	if (!PlayerPawn)
	{
		InitializePlayerFlow();
		if (!PlayerPawn && ElapsedRealSeconds >= 5.0)
		{
			GameInstance->FailSmokeTest(TEXT("Player pawn was not created or possessed"));
		}
		return;
	}
	if (!PlayerPawn->GetHealthComponent() || PlayerPawn->GetHealthComponent()->IsDead())
	{
		GameInstance->FailSmokeTest(TEXT("Player pawn is missing a living health component"));
		return;
	}

	// Drive the same public input/combat surface used by a human player.  The
	// snapshot prevents asynchronous deaths from invalidating the director set.
	const TArray<TWeakObjectPtr<AQREnemyBase>> EnemySnapshot = WaveDirector->GetLivingEnemies().Array();
	AActor* NearestTarget = nullptr;
	float NearestDistanceSquared = TNumericLimits<float>::Max();
	for (const TWeakObjectPtr<AQREnemyBase>& EnemyPtr : EnemySnapshot)
	{
		AQREnemyBase* Enemy = EnemyPtr.Get();
		if (!Enemy || Enemy->IsDead())
		{
			continue;
		}
		const float DistanceSquared = FVector::DistSquared2D(PlayerPawn->GetActorLocation(), Enemy->GetActorLocation());
		if (DistanceSquared < NearestDistanceSquared)
		{
			NearestDistanceSquared = DistanceSquared;
			NearestTarget = Enemy;
		}
	}
	if (BossSentinel && BossSentinel->GetHealthComponent() && !BossSentinel->GetHealthComponent()->IsDead())
	{
		const float BossDistanceSquared = FVector::DistSquared2D(PlayerPawn->GetActorLocation(), BossSentinel->GetActorLocation());
		if (BossDistanceSquared < NearestDistanceSquared)
		{
			NearestTarget = BossSentinel;
			NearestDistanceSquared = BossDistanceSquared;
		}
	}

	if (!NearestTarget)
	{
		PlayerPawn->SetMoveInput(FVector2D::ZeroVector);
		PlayerPawn->SetFireHeld(false);
		return;
	}

	const FVector PlayerLocation = PlayerPawn->GetActorLocation();
	FVector ToTarget = NearestTarget->GetActorLocation() - PlayerLocation;
	ToTarget.Z = 0.0f;
	const float Distance = FMath::Sqrt(NearestDistanceSquared);
	FVector DesiredMove = ToTarget.GetSafeNormal2D();
	if (Distance < 500.0f)
	{
		DesiredMove *= -1.0f;
	}
	else if (Distance <= 1100.0f)
	{
		DesiredMove = FVector(-DesiredMove.Y, DesiredMove.X, 0.0f);
	}
	PlayerPawn->SetAimWorldPoint(NearestTarget->GetActorLocation());
	PlayerPawn->SetMoveInput(FVector2D(DesiredMove.Y, DesiredMove.X));
	PlayerPawn->SetFireHeld(true);
	PlayerPawn->TryDash();
	PlayerPawn->TryRadialPulse();
}

void AQRGameMode::HandleWaveStatus(const EQRRunState RunState, const FName WaveId, const int32 RemainingEnemies)
{
	int32 WaveIndex = 0;
	switch (RunState)
	{
	case EQRRunState::TutorialWave: WaveIndex = 1; break;
	case EQRRunState::MixedWave: WaveIndex = 2; break;
	case EQRRunState::EliteWave: WaveIndex = 3; break;
	case EQRRunState::BossIntro:
	case EQRRunState::BossFight: WaveIndex = 4; break;
	default: break;
	}
	if (QuarterRunHUD) QuarterRunHUD->SetWaveStatus(FText::FromName(WaveId), WaveIndex, RemainingEnemies);
}

void AQRGameMode::HandleWaveUpgradeRequested(const int32 UpgradeNodeIndex)
{
	const TArray<EQRUpgradeId> Choices = BuildUpgradeChoices(UpgradeNodeIndex);
	PresentUpgrade(Choices);
	if (const UQRGameInstance* GI = GetGameInstance<UQRGameInstance>(); GI && GI->IsSmokeTest() && !Choices.IsEmpty())
	{
		ResolveUpgradeChoice(Choices[0]);
	}
}

void AQRGameMode::HandleBossRequested(const FVector SpawnLocation)
{
	if (!GetWorld() || BossSentinel) return;
	const FTransform Transform(FRotator::ZeroRotator, SpawnLocation);
	BossSentinel = GetWorld()->SpawnActorDeferred<AQRBossSentinel>(AQRBossSentinel::StaticClass(), Transform, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!BossSentinel) return;
	BossSentinel->OnPhaseChanged.AddUniqueDynamic(this, &AQRGameMode::HandleBossPhaseChanged);
	BossSentinel->OnBossHealthChanged.AddUniqueDynamic(this, &AQRGameMode::HandleBossHealthChanged);
	BossSentinel->OnVictoryRequested.AddUniqueDynamic(this, &AQRGameMode::HandleBossVictoryRequested);
	BossSentinel->FinishSpawning(Transform);
	BossSentinel->ActivateBoss();
}

void AQRGameMode::HandleWaveIntensity(const float Intensity)
{
	if (BGMDirector) BGMDirector->SetCombatIntensity(Intensity);
}

void AQRGameMode::HandleTutorialHint(const FText HintText)
{
	if (QuarterRunHUD) QuarterRunHUD->ShowHint(HintText, 2.5f);
}

void AQRGameMode::HandleBossPhaseChanged(const int32 NewPhase)
{
	if (BGMDirector) BGMDirector->SetBossPhase(NewPhase);
	if (UQRGameInstance* GI = GetGameInstance<UQRGameInstance>()) GI->MarkBossPhaseSeen(NewPhase);
}

void AQRGameMode::HandleBossHealthChanged(const float CurrentHealth, const float MaximumHealth)
{
	if (QuarterRunHUD) QuarterRunHUD->SetBossHealth(NSLOCTEXT("QuarterRun", "BossName", "FOUNDRY SENTINEL"), CurrentHealth, MaximumHealth, true);
}

void AQRGameMode::HandleBossVictoryRequested()
{
	if (WaveDirector) WaveDirector->NotifyBossDefeated();
	if (BGMDirector) BGMDirector->FadeToVictory();
	if (QuarterRunHUD) QuarterRunHUD->SetBossHealth(FText::GetEmpty(), 0.0f, 1.0f, false);
	HandleVictory();
}
