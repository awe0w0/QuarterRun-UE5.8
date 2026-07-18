#include "QRPlayerController.h"

#include "EnhancedActionKeyMapping.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "QRPlayerPawn.h"

namespace QRRuntimeInput
{
	void MapAxisKey(
		UInputMappingContext* Context,
		const UInputAction* Action,
		const FKey Key,
		const bool bSwizzleToY,
		const bool bNegate)
	{
		FEnhancedActionKeyMapping& Mapping = Context->MapKey(Action, Key);
		if (bNegate)
		{
			UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(Context);
			Negate->bX = true;
			Negate->bY = true;
			Negate->bZ = true;
			Mapping.Modifiers.Add(Negate);
		}
		if (bSwizzleToY)
		{
			UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Context);
			Swizzle->Order = EInputAxisSwizzle::YXZ;
			Mapping.Modifiers.Add(Swizzle);
		}
	}
}

AQRPlayerController::AQRPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Crosshairs;
}

void AQRPlayerController::BeginPlay()
{
	Super::BeginPlay();
	CreateRuntimeInput();
	RefreshMappingContexts();
	SetUIInputMode(false);
}

void AQRPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			if (GameplayMappingContext)
			{
				Subsystem->RemoveMappingContext(GameplayMappingContext);
			}
			if (UIMappingContext)
			{
				Subsystem->RemoveMappingContext(UIMappingContext);
			}
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AQRPlayerController::PlayerTick(const float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (!bGameplayInputEnabled || bUIInputMode || IsPaused())
	{
		return;
	}

	float MouseDeltaX = 0.0f;
	float MouseDeltaY = 0.0f;
	GetInputMouseDelta(MouseDeltaX, MouseDeltaY);
	if (!FMath::IsNearlyZero(MouseDeltaX) || !FMath::IsNearlyZero(MouseDeltaY))
	{
		bUsingGamepadAim = false;
	}

	if (!bUsingGamepadAim)
	{
		UpdateMouseAim();
	}
}

void AQRPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	CreateRuntimeInput();

	if (bInputBindingsInstalled)
	{
		return;
	}

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogTemp, Error, TEXT("QuarterRun requires UEnhancedInputComponent on AQRPlayerController."));
		return;
	}

	EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AQRPlayerController::HandleMove);
	EnhancedInput->BindAction(MoveAction, ETriggerEvent::Completed, this, &AQRPlayerController::HandleMoveCompleted);
	EnhancedInput->BindAction(MoveAction, ETriggerEvent::Canceled, this, &AQRPlayerController::HandleMoveCompleted);
	EnhancedInput->BindAction(AimAction, ETriggerEvent::Triggered, this, &AQRPlayerController::HandleGamepadAim);
	EnhancedInput->BindAction(FireAction, ETriggerEvent::Started, this, &AQRPlayerController::HandleFireStarted);
	EnhancedInput->BindAction(FireAction, ETriggerEvent::Completed, this, &AQRPlayerController::HandleFireCompleted);
	EnhancedInput->BindAction(FireAction, ETriggerEvent::Canceled, this, &AQRPlayerController::HandleFireCompleted);
	EnhancedInput->BindAction(DashAction, ETriggerEvent::Started, this, &AQRPlayerController::HandleDash);
	EnhancedInput->BindAction(PulseAction, ETriggerEvent::Started, this, &AQRPlayerController::HandlePulse);
	EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &AQRPlayerController::HandlePause);
	EnhancedInput->BindAction(UIConfirmAction, ETriggerEvent::Started, this, &AQRPlayerController::HandleUIConfirm);
	EnhancedInput->BindAction(UIBackAction, ETriggerEvent::Started, this, &AQRPlayerController::HandleUIBack);
	bInputBindingsInstalled = true;
}

void AQRPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	ReleaseGameplayInput();
	UpdateMouseAim();
}

void AQRPlayerController::SetGameplayInputEnabled(const bool bEnabled)
{
	if (!bEnabled)
	{
		ReleaseGameplayInput();
	}
	bGameplayInputEnabled = bEnabled;
	RefreshMappingContexts();
}

void AQRPlayerController::SetUIInputMode(const bool bUIOnly)
{
	if (bUIOnly)
	{
		ReleaseGameplayInput();
		// Keep controller input flowing so the transient UI Confirm/Back actions
		// can execute while paused; only the UI mapping context is active here.
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
		bShowMouseCursor = true;
	}
	else
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
		bShowMouseCursor = true;
	}

	bUIInputMode = bUIOnly;
	RefreshMappingContexts();
}

void AQRPlayerController::ReleaseGameplayInput()
{
	if (AQRPlayerPawn* QuarterRunPawn = GetQuarterRunPawn())
	{
		QuarterRunPawn->SetMoveInput(FVector2D::ZeroVector);
		QuarterRunPawn->SetFireHeld(false);
	}
}

AQRPlayerPawn* AQRPlayerController::GetQuarterRunPawn() const
{
	return Cast<AQRPlayerPawn>(GetPawn());
}

void AQRPlayerController::CreateRuntimeInput()
{
	if (GameplayMappingContext)
	{
		return;
	}

	GameplayMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_QuarterRun_Runtime"));
	UIMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_QuarterRun_UI_Runtime"));

	MoveAction = NewObject<UInputAction>(this, TEXT("IA_Move_Runtime"));
	MoveAction->ValueType = EInputActionValueType::Axis2D;
	MoveAction->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;

	AimAction = NewObject<UInputAction>(this, TEXT("IA_Aim_Runtime"));
	AimAction->ValueType = EInputActionValueType::Axis2D;
	AimAction->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;
	UInputModifierDeadZone* AimDeadZone = NewObject<UInputModifierDeadZone>(AimAction);
	AimDeadZone->LowerThreshold = 0.22f;
	AimDeadZone->UpperThreshold = 1.0f;
	AimDeadZone->Type = EDeadZoneType::Radial;
	AimAction->Modifiers.Add(AimDeadZone);

	FireAction = NewObject<UInputAction>(this, TEXT("IA_Fire_Runtime"));
	DashAction = NewObject<UInputAction>(this, TEXT("IA_Dash_Runtime"));
	PulseAction = NewObject<UInputAction>(this, TEXT("IA_RadialPulse_Runtime"));
	PauseAction = NewObject<UInputAction>(this, TEXT("IA_Pause_Runtime"));
	PauseAction->bTriggerWhenPaused = true;
	UIConfirmAction = NewObject<UInputAction>(this, TEXT("IA_UIConfirm_Runtime"));
	UIConfirmAction->bTriggerWhenPaused = true;
	UIBackAction = NewObject<UInputAction>(this, TEXT("IA_UIBack_Runtime"));
	UIBackAction->bTriggerWhenPaused = true;

	QRRuntimeInput::MapAxisKey(GameplayMappingContext, MoveAction, EKeys::W, true, false);
	QRRuntimeInput::MapAxisKey(GameplayMappingContext, MoveAction, EKeys::S, true, true);
	QRRuntimeInput::MapAxisKey(GameplayMappingContext, MoveAction, EKeys::D, false, false);
	QRRuntimeInput::MapAxisKey(GameplayMappingContext, MoveAction, EKeys::A, false, true);
	QRRuntimeInput::MapAxisKey(GameplayMappingContext, MoveAction, EKeys::Gamepad_LeftX, false, false);
	QRRuntimeInput::MapAxisKey(GameplayMappingContext, MoveAction, EKeys::Gamepad_LeftY, true, false);

	QRRuntimeInput::MapAxisKey(GameplayMappingContext, AimAction, EKeys::Gamepad_RightX, false, false);
	QRRuntimeInput::MapAxisKey(GameplayMappingContext, AimAction, EKeys::Gamepad_RightY, true, false);

	GameplayMappingContext->MapKey(FireAction, EKeys::LeftMouseButton);
	GameplayMappingContext->MapKey(FireAction, EKeys::Gamepad_RightTrigger);
	GameplayMappingContext->MapKey(DashAction, EKeys::SpaceBar);
	GameplayMappingContext->MapKey(DashAction, EKeys::Gamepad_FaceButton_Bottom);
	GameplayMappingContext->MapKey(PulseAction, EKeys::Q);
	GameplayMappingContext->MapKey(PulseAction, EKeys::Gamepad_LeftShoulder);
	GameplayMappingContext->MapKey(PauseAction, EKeys::Escape);
	GameplayMappingContext->MapKey(PauseAction, EKeys::Gamepad_Special_Right);

	UIMappingContext->MapKey(UIConfirmAction, EKeys::Enter);
	UIMappingContext->MapKey(UIConfirmAction, EKeys::LeftMouseButton);
	UIMappingContext->MapKey(UIConfirmAction, EKeys::Gamepad_FaceButton_Bottom);
	UIMappingContext->MapKey(UIBackAction, EKeys::Escape);
	UIMappingContext->MapKey(UIBackAction, EKeys::Gamepad_FaceButton_Right);
}

void AQRPlayerController::RefreshMappingContexts()
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (!LocalPlayer || !GameplayMappingContext || !UIMappingContext)
	{
		return;
	}

	UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	if (!Subsystem)
	{
		return;
	}

	Subsystem->RemoveMappingContext(GameplayMappingContext);
	Subsystem->RemoveMappingContext(UIMappingContext);
	if (bUIInputMode)
	{
		Subsystem->AddMappingContext(UIMappingContext, 100);
	}
	else if (bGameplayInputEnabled)
	{
		Subsystem->AddMappingContext(GameplayMappingContext, 0);
	}
}

void AQRPlayerController::UpdateMouseAim()
{
	AQRPlayerPawn* QuarterRunPawn = GetQuarterRunPawn();
	if (!QuarterRunPawn)
	{
		return;
	}

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	FVector RayOrigin;
	FVector RayDirection;
	if (!GetMousePosition(MouseX, MouseY)
		|| !DeprojectScreenPositionToWorld(MouseX, MouseY, RayOrigin, RayDirection)
		|| FMath::IsNearlyZero(RayDirection.Z))
	{
		return;
	}

	const float PlaneDistance = -RayOrigin.Z / RayDirection.Z;
	if (PlaneDistance < 0.0f)
	{
		return;
	}

	FVector AimPoint = RayOrigin + RayDirection * PlaneDistance;
	AimPoint.Z = 0.0f;
	QuarterRunPawn->SetAimWorldPoint(AimPoint);
}

void AQRPlayerController::HandleMove(const FInputActionValue& Value)
{
	if (bGameplayInputEnabled && !bUIInputMode)
	{
		if (AQRPlayerPawn* QuarterRunPawn = GetQuarterRunPawn())
		{
			QuarterRunPawn->SetMoveInput(Value.Get<FVector2D>());
		}
	}
}

void AQRPlayerController::HandleMoveCompleted(const FInputActionValue& Value)
{
	if (AQRPlayerPawn* QuarterRunPawn = GetQuarterRunPawn())
	{
		QuarterRunPawn->SetMoveInput(FVector2D::ZeroVector);
	}
}

void AQRPlayerController::HandleGamepadAim(const FInputActionValue& Value)
{
	if (!bGameplayInputEnabled || bUIInputMode)
	{
		return;
	}

	const FVector2D AimValue = Value.Get<FVector2D>();
	if (AimValue.SizeSquared() >= FMath::Square(0.01f))
	{
		bUsingGamepadAim = true;
		if (AQRPlayerPawn* QuarterRunPawn = GetQuarterRunPawn())
		{
			QuarterRunPawn->SetAimDirection(AimValue);
		}
	}
}

void AQRPlayerController::HandleFireStarted(const FInputActionValue& Value)
{
	if (bGameplayInputEnabled && !bUIInputMode)
	{
		if (AQRPlayerPawn* QuarterRunPawn = GetQuarterRunPawn())
		{
			QuarterRunPawn->SetFireHeld(true);
		}
	}
}

void AQRPlayerController::HandleFireCompleted(const FInputActionValue& Value)
{
	if (AQRPlayerPawn* QuarterRunPawn = GetQuarterRunPawn())
	{
		QuarterRunPawn->SetFireHeld(false);
	}
}

void AQRPlayerController::HandleDash(const FInputActionValue& Value)
{
	if (bGameplayInputEnabled && !bUIInputMode)
	{
		if (AQRPlayerPawn* QuarterRunPawn = GetQuarterRunPawn())
		{
			QuarterRunPawn->TryDash();
		}
	}
}

void AQRPlayerController::HandlePulse(const FInputActionValue& Value)
{
	if (bGameplayInputEnabled && !bUIInputMode)
	{
		if (AQRPlayerPawn* QuarterRunPawn = GetQuarterRunPawn())
		{
			QuarterRunPawn->TryRadialPulse();
		}
	}
}

void AQRPlayerController::HandlePause(const FInputActionValue& Value)
{
	if (bUIInputMode || IsPaused())
	{
		return;
	}

	ReleaseGameplayInput();
	bControllerPauseActive = SetPause(true);
	if (bControllerPauseActive)
	{
		SetUIInputMode(true);
		OnPauseChanged.Broadcast(true);
	}
}

void AQRPlayerController::HandleUIConfirm(const FInputActionValue& Value)
{
	if (bUIInputMode)
	{
		OnUIConfirmRequested.Broadcast();
	}
}

void AQRPlayerController::HandleUIBack(const FInputActionValue& Value)
{
	if (!bUIInputMode)
	{
		return;
	}

	OnUIBackRequested.Broadcast();
	if (bControllerPauseActive)
	{
		SetPause(false);
		bControllerPauseActive = false;
		SetUIInputMode(false);
		OnPauseChanged.Broadcast(false);
	}
}
