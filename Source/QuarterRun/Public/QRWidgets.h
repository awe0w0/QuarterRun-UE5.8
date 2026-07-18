#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "QRTypes.h"

#include "QRWidgets.generated.h"

class UBorder;
class UButton;
class UCheckBox;
class UComboBoxString;
class UHorizontalBox;
class UImage;
class UOverlay;
class UProgressBar;
class UQRSettingsWidget;
class USlider;
class UTextBlock;
class UVerticalBox;
class UWidget;
class UWidgetTree;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FQRSettingsClosedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRUpgradeChosenSignature, EQRUpgradeId, UpgradeId);

/** Shared constructors and visual defaults for the fully native QuarterRun UI. */
UCLASS()
class QUARTERRUN_API UQRWidgetFactory final : public UObject
{
	GENERATED_BODY()

public:
	static UTextBlock* MakeText(UWidgetTree* Tree, FName Name, const FText& Text, int32 Size = 20,
		const FLinearColor& Color = FLinearColor::White);
	static UButton* MakeButton(UWidgetTree* Tree, FName Name, const FText& Label, int32 Size = 22);
	static UBorder* MakePanel(UWidgetTree* Tree, FName Name, const FLinearColor& Color,
		const FMargin& Padding = FMargin(24.0f));
	static void AddSpacedChild(UVerticalBox* Box, UWidget* Child, float TopPadding = 6.0f,
		float BottomPadding = 6.0f);
};

/** Main menu with one focused navigation column plus modal settings and credits. */
UCLASS()
class QUARTERRUN_API UQRMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void BuildWidgetTree();

	UFUNCTION()
	void HandleStartClicked();

	UFUNCTION()
	void HandleSettingsClicked();

	UFUNCTION()
	void HandleCreditsClicked();

	UFUNCTION()
	void HandleQuitClicked();

	UFUNCTION()
	void HandleCreditsClosed();

	UFUNCTION()
	void HandleSettingsClosed();

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> MenuPanel;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> CreditsPanel;

	UPROPERTY(Transient)
	TObjectPtr<UButton> StartButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> CreditsCloseButton;

	UPROPERTY(Transient)
	TObjectPtr<UQRSettingsWidget> SettingsWidget;
};

/** Persistent graphics and independent three-bus volume controls. */
UCLASS()
class QUARTERRUN_API UQRSettingsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Settings")
	FQRSettingsClosedSignature OnClosed;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void BuildWidgetTree();
	void PopulateFromCurrentSettings();
	void ApplyVolumeValues();
	UHorizontalBox* MakeSettingRow(const FText& Label, UWidget* Control);

	UFUNCTION()
	void HandleApplyClicked();

	UFUNCTION()
	void HandleDefaultsClicked();

	UFUNCTION()
	void HandleBackClicked();

	UFUNCTION()
	void HandleMasterVolumeChanged(float Value);

	UFUNCTION()
	void HandleMusicVolumeChanged(float Value);

	UFUNCTION()
	void HandleSFXVolumeChanged(float Value);

	UPROPERTY(Transient)
	TObjectPtr<UComboBoxString> ResolutionCombo;

	UPROPERTY(Transient)
	TObjectPtr<UComboBoxString> WindowModeCombo;

	UPROPERTY(Transient)
	TObjectPtr<UComboBoxString> QualityCombo;

	UPROPERTY(Transient)
	TObjectPtr<UCheckBox> VSyncCheckBox;

	UPROPERTY(Transient)
	TObjectPtr<USlider> MasterSlider;

	UPROPERTY(Transient)
	TObjectPtr<USlider> MusicSlider;

	UPROPERTY(Transient)
	TObjectPtr<USlider> SFXSlider;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MasterValueText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MusicValueText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SFXValueText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ApplyButton;

	bool bPopulating = false;
	bool bClosing = false;
};

/** Combat HUD. Values are updated in-place and the widget tree is never rebuilt per frame. */
UCLASS()
class QUARTERRUN_API UQRHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetHealth(float Current, float Maximum);
	void SetExperience(int32 Experience, int32 Level);
	void SetCooldowns(float DashRemaining, float PulseRemaining);
	void SetWaveStatus(const FText& Segment, int32 WaveIndex, int32 RemainingEnemies);
	void SetBossHealth(const FText& BossName, float Current, float Maximum, bool bVisible);
	void ShowHint(const FText& Hint, float Duration = 3.0f);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;

private:
	void BuildWidgetTree();

	UFUNCTION()
	void HideHint();

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HealthBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HealthText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> ExperienceBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ExperienceText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CooldownText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WaveText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> BossPanel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BossNameText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> BossHealthBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;

	FTimerHandle HintTimerHandle;
};

/** Three-option level-up modal with mouse, number-key and gamepad navigation. */
UCLASS()
class QUARTERRUN_API UQRUpgradeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ConfigureChoices(const TArray<EQRUpgradeId>& InChoices);

	UPROPERTY(BlueprintAssignable, Category = "QuarterRun|Upgrade")
	FQRUpgradeChosenSignature OnUpgradeChosen;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void BuildWidgetTree();
	void SelectChoice(int32 Index);
	void MoveSelection(int32 Direction);
	void ConfirmSelection();
	void RefreshChoiceVisuals();
	static FText GetUpgradeName(EQRUpgradeId UpgradeId);
	static FText GetUpgradeDescription(EQRUpgradeId UpgradeId);

	UFUNCTION()
	void HandleChoiceOne();

	UFUNCTION()
	void HandleChoiceTwo();

	UFUNCTION()
	void HandleChoiceThree();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> ChoiceButtons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ChoiceNameTexts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ChoiceLevelTexts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ChoiceDescriptionTexts;

	TArray<EQRUpgradeId> Choices;
	int32 SelectedIndex = 0;
	bool bChoiceCommitted = false;
};

/** Pause modal. It owns a settings sub-flow and restores focus when settings closes. */
UCLASS()
class QUARTERRUN_API UQRPauseWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void BuildWidgetTree();

	UFUNCTION()
	void HandleResumeClicked();

	UFUNCTION()
	void HandleSettingsClicked();

	UFUNCTION()
	void HandleRestartClicked();

	UFUNCTION()
	void HandleMenuClicked();

	UFUNCTION()
	void HandleSettingsClosed();

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> PausePanel;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ResumeButton;

	UPROPERTY(Transient)
	TObjectPtr<UQRSettingsWidget> SettingsWidget;
};

/** Shared victory/defeat presentation with run statistics and two-click recovery. */
UCLASS()
class QUARTERRUN_API UQRResultWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ConfigureResult(bool bVictory, float ElapsedSeconds, int32 Kills, float DamageTaken,
		const TArray<FString>& Upgrades);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	void BuildWidgetTree();

	UFUNCTION()
	void HandleRestartClicked();

	UFUNCTION()
	void HandleMenuClicked();

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResultTitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatisticsText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> RestartButton;

	bool bConfigured = false;
};
