#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "QRPlayerController.generated.h"

class AQRPlayerPawn;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRPauseChangedSignature, bool, bPaused);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FQRUIActionSignature);

/** Player controller that owns all transient Enhanced Input assets. */
UCLASS()
class QUARTERRUN_API AQRPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AQRPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;

	/** Releases held fire/movement and enables or disables gameplay action handling. */
	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Input")
	void SetGameplayInputEnabled(bool bEnabled);

	/** Swaps between the runtime gameplay and UI mapping contexts. */
	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Input")
	void SetUIInputMode(bool bUIOnly);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Input")
	void ReleaseGameplayInput();

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Input")
	bool IsUsingUIInput() const { return bUIInputMode; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Input")
	AQRPlayerPawn* GetQuarterRunPawn() const;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Input")
	FQRPauseChangedSignature OnPauseChanged;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Input")
	FQRUIActionSignature OnUIConfirmRequested;

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Input")
	FQRUIActionSignature OnUIBackRequested;

private:
	void CreateRuntimeInput();
	void RefreshMappingContexts();
	void UpdateMouseAim();
	void HandleMove(const FInputActionValue& Value);
	void HandleMoveCompleted(const FInputActionValue& Value);
	void HandleGamepadAim(const FInputActionValue& Value);
	void HandleFireStarted(const FInputActionValue& Value);
	void HandleFireCompleted(const FInputActionValue& Value);
	void HandleDash(const FInputActionValue& Value);
	void HandlePulse(const FInputActionValue& Value);
	void HandlePause(const FInputActionValue& Value);
	void HandleUIConfirm(const FInputActionValue& Value);
	void HandleUIBack(const FInputActionValue& Value);

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> GameplayMappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> UIMappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DashAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PulseAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> UIConfirmAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> UIBackAction;

	bool bGameplayInputEnabled = true;
	bool bUIInputMode = false;
	bool bUsingGamepadAim = false;
	bool bControllerPauseActive = false;
	bool bInputBindingsInstalled = false;
};
