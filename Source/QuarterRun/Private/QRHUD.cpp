#include "QRHUD.h"

#include "QRGameMode.h"
#include "QRHealthComponent.h"
#include "QRPlayerPawn.h"
#include "QRWidgets.h"

#include "Blueprint/UserWidget.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void AQRHUD::BeginPlay()
{
	Super::BeginPlay();
	CreateBaseHUD();
	if (APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		BindToPlayer(Cast<AQRPlayerPawn>(PlayerController->GetPawn()));
	}
}

void AQRHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AQRPlayerPawn* Player = BoundPlayer.Get())
	{
		Player->OnCooldownsChanged.RemoveDynamic(this, &AQRHUD::HandleCooldownsChanged);
		Player->OnExperienceChanged.RemoveDynamic(this, &AQRHUD::HandleExperienceChanged);
		if (UQRHealthComponent* Health = Player->GetHealthComponent())
		{
			Health->OnHealthChanged.RemoveAll(this);
		}
	}
	BoundPlayer.Reset();
	for (UUserWidget* Widget : {static_cast<UUserWidget*>(UpgradeWidget.Get()), static_cast<UUserWidget*>(PauseWidget.Get()),
		static_cast<UUserWidget*>(ResultWidget.Get()), static_cast<UUserWidget*>(HUDWidget.Get())})
	{
		if (Widget)
		{
			Widget->RemoveFromParent();
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AQRHUD::CreateBaseHUD()
{
	if (HUDWidget)
	{
		return;
	}
	APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PlayerController || !PlayerController->IsLocalController())
	{
		return;
	}
	HUDWidget = CreateWidget<UQRHUDWidget>(PlayerController, UQRHUDWidget::StaticClass());
	if (HUDWidget)
	{
		HUDWidget->AddToViewport(10);
		HUDWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void AQRHUD::BindToPlayer(AQRPlayerPawn* PlayerPawn)
{
	CreateBaseHUD();
	if (!PlayerPawn || !HUDWidget || BoundPlayer.Get() == PlayerPawn)
	{
		return;
	}
	if (AQRPlayerPawn* PreviousPlayer = BoundPlayer.Get())
	{
		PreviousPlayer->OnCooldownsChanged.RemoveDynamic(this, &AQRHUD::HandleCooldownsChanged);
		PreviousPlayer->OnExperienceChanged.RemoveDynamic(this, &AQRHUD::HandleExperienceChanged);
		if (UQRHealthComponent* PreviousHealth = PreviousPlayer->GetHealthComponent())
		{
			PreviousHealth->OnHealthChanged.RemoveAll(this);
		}
	}

	BoundPlayer = PlayerPawn;
	PlayerPawn->OnCooldownsChanged.AddUniqueDynamic(this, &AQRHUD::HandleCooldownsChanged);
	PlayerPawn->OnExperienceChanged.AddUniqueDynamic(this, &AQRHUD::HandleExperienceChanged);
	if (UQRHealthComponent* Health = PlayerPawn->GetHealthComponent())
	{
		Health->OnHealthChanged.AddUObject(this, &AQRHUD::HandleHealthChanged);
		HandleHealthChanged(Health->GetHealth(), Health->GetMaxHealth());
	}
	HandleExperienceChanged(PlayerPawn->GetExperience(), PlayerPawn->GetPlayerLevel());
	HandleCooldownsChanged(PlayerPawn->GetDashCooldownRemaining(), PlayerPawn->GetPulseCooldownRemaining());
}

void AQRHUD::SetWaveStatus(const FText& Segment, const int32 WaveIndex, const int32 RemainingEnemies)
{
	if (HUDWidget)
	{
		HUDWidget->SetWaveStatus(Segment, WaveIndex, RemainingEnemies);
	}
}

void AQRHUD::SetBossHealth(const FText& BossName, const float Current, const float Maximum, const bool bVisible)
{
	if (HUDWidget)
	{
		HUDWidget->SetBossHealth(BossName, Current, Maximum, bVisible);
	}
}

void AQRHUD::ShowHint(const FText& Hint, const float Duration)
{
	if (HUDWidget)
	{
		HUDWidget->ShowHint(Hint, Duration);
	}
}

void AQRHUD::ShowUpgradeSelection(const TArray<EQRUpgradeId>& Choices)
{
	if (ResultWidget || UpgradeWidget || Choices.IsEmpty())
	{
		return;
	}
	APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PlayerController)
	{
		return;
	}
	UpgradeWidget = CreateWidget<UQRUpgradeWidget>(PlayerController, UQRUpgradeWidget::StaticClass());
	if (UpgradeWidget)
	{
		UpgradeWidget->ConfigureChoices(Choices);
		UpgradeWidget->OnUpgradeChosen.AddDynamic(this, &AQRHUD::HandleUpgradeChosen);
		UpgradeWidget->AddToViewport(200);
	}
}

void AQRHUD::HideUpgradeSelection()
{
	if (UpgradeWidget)
	{
		UpgradeWidget->OnUpgradeChosen.RemoveDynamic(this, &AQRHUD::HandleUpgradeChosen);
		UpgradeWidget->RemoveFromParent();
		UpgradeWidget = nullptr;
	}
}

void AQRHUD::ShowPauseMenu(const bool bShow)
{
	if (!bShow)
	{
		if (PauseWidget)
		{
			PauseWidget->RemoveFromParent();
			PauseWidget = nullptr;
		}
		return;
	}
	if (PauseWidget || ResultWidget || UpgradeWidget)
	{
		return;
	}
	APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (PlayerController)
	{
		PauseWidget = CreateWidget<UQRPauseWidget>(PlayerController, UQRPauseWidget::StaticClass());
		if (PauseWidget)
		{
			PauseWidget->AddToViewport(250);
		}
	}
}

void AQRHUD::ShowResult(const bool bVictory, const float ElapsedSeconds, const int32 Kills,
	const float DamageTaken, const TArray<FString>& Upgrades)
{
	HideUpgradeSelection();
	ShowPauseMenu(false);
	if (ResultWidget)
	{
		return;
	}
	APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PlayerController)
	{
		return;
	}
	ResultWidget = CreateWidget<UQRResultWidget>(PlayerController, UQRResultWidget::StaticClass());
	if (ResultWidget)
	{
		ResultWidget->ConfigureResult(bVictory, ElapsedSeconds, Kills, DamageTaken, Upgrades);
		ResultWidget->AddToViewport(500);
	}
}

void AQRHUD::HandleCooldownsChanged(const float DashRemaining, const float PulseRemaining)
{
	if (HUDWidget)
	{
		HUDWidget->SetCooldowns(DashRemaining, PulseRemaining);
	}
}

void AQRHUD::HandleExperienceChanged(const int32 Experience, const int32 Level)
{
	if (HUDWidget)
	{
		HUDWidget->SetExperience(Experience, Level);
	}
}

void AQRHUD::HandleUpgradeChosen(const EQRUpgradeId UpgradeId)
{
	HideUpgradeSelection();
	if (AQRGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
	{
		GameMode->ResolveUpgradeChoice(UpgradeId);
	}
}

void AQRHUD::HandleHealthChanged(const float Current, const float Maximum)
{
	if (HUDWidget)
	{
		HUDWidget->SetHealth(Current, Maximum);
	}
}
