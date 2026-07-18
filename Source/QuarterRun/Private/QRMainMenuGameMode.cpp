#include "QRMainMenuGameMode.h"

#include "QRGameInstance.h"
#include "QRAudioSubsystem.h"
#include "QRWidgets.h"

#include "Camera/CameraActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

AQRMainMenuGameMode::AQRMainMenuGameMode()
{
	DefaultPawnClass = nullptr;
	SpectatorClass = nullptr;
	bStartPlayersAsSpectators = true;
}

void AQRMainMenuGameMode::BeginPlay()
{
	Super::BeginPlay();
	UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>();
	if (GameInstance)
	{
		GameInstance->MarkMenuLoaded();
		if (UQRAudioSubsystem* Audio = GameInstance->GetSubsystem<UQRAudioSubsystem>())
		{
			Audio->PlayMenuMusic();
		}
	}

	APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (PlayerController && PlayerController->IsLocalController())
	{
		for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
		{
			PlayerController->SetViewTarget(*It);
			break;
		}
		MainMenuWidget = CreateWidget<UQRMainMenuWidget>(PlayerController, UQRMainMenuWidget::StaticClass());
		if (MainMenuWidget)
		{
			MainMenuWidget->AddToViewport(100);
			PlayerController->bShowMouseCursor = true;
			PlayerController->bEnableClickEvents = true;
			PlayerController->bEnableMouseOverEvents = true;
			FInputModeUIOnly InputMode;
			InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			InputMode.SetWidgetToFocus(MainMenuWidget->TakeWidget());
			PlayerController->SetInputMode(InputMode);
		}
	}

	if (GameInstance && GameInstance->IsSmokeTest() && !GameInstance->IsSmokeReturningToMenu())
	{
		GetWorldTimerManager().SetTimer(SmokeStartTimerHandle, this, &AQRMainMenuGameMode::StartSmokeRun, 0.35f, false);
	}
}

void AQRMainMenuGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(SmokeStartTimerHandle);
	if (MainMenuWidget)
	{
		MainMenuWidget->RemoveFromParent();
		MainMenuWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AQRMainMenuGameMode::StartSmokeRun()
{
	if (UQRGameInstance* GameInstance = GetGameInstance<UQRGameInstance>())
	{
		GameInstance->StartNewRun();
	}
}
