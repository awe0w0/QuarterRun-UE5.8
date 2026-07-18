#include "QRWidgets.h"

#include "QRGameInstance.h"
#include "QRGameMode.h"
#include "QRPlayerPawn.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/ProgressBar.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "QuarterRunNativeUI"

namespace
{
	const FLinearColor QRPanelColor(0.018f, 0.035f, 0.055f, 0.96f);
	const FLinearColor QRPanelLightColor(0.035f, 0.075f, 0.105f, 0.98f);
	const FLinearColor QRAccentColor(0.02f, 0.82f, 0.92f, 1.0f);
	const FLinearColor QRMutedColor(0.55f, 0.68f, 0.72f, 1.0f);

	UCanvasPanelSlot* AddCanvasChild(UCanvasPanel* Canvas, UWidget* Child, const FAnchors& Anchors,
		const FMargin& Offsets, const FVector2D& Alignment = FVector2D::ZeroVector)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Child);
		Slot->SetAnchors(Anchors);
		Slot->SetOffsets(Offsets);
		Slot->SetAlignment(Alignment);
		return Slot;
	}

	void SetButtonLabel(UButton* Button, const FText& Label)
	{
		if (Button)
		{
			if (UTextBlock* Text = Cast<UTextBlock>(Button->GetChildAt(0)))
			{
				Text->SetText(Label);
			}
		}
	}

	FText FormatSeconds(const float Seconds)
	{
		const int32 TotalSeconds = FMath::Max(0, FMath::RoundToInt(Seconds));
		return FText::FromString(FString::Printf(TEXT("%02d:%02d"), TotalSeconds / 60, TotalSeconds % 60));
	}

	AQRGameMode* GetQuarterRunGameMode(const UWidget* Widget)
	{
		return Widget && Widget->GetWorld() ? Widget->GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	}

	UQRGameInstance* GetQuarterRunGameInstance(const UObject* Context)
	{
		return Context && Context->GetWorld() ? Context->GetWorld()->GetGameInstance<UQRGameInstance>() : nullptr;
	}
}

UTextBlock* UQRWidgetFactory::MakeText(UWidgetTree* Tree, const FName Name, const FText& Text,
	const int32 Size, const FLinearColor& Color)
{
	check(Tree);
	UTextBlock* TextBlock = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
	TextBlock->SetText(Text);
	TextBlock->SetColorAndOpacity(FSlateColor(Color));
	TextBlock->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size));
	TextBlock->SetJustification(ETextJustify::Center);
	TextBlock->SetAutoWrapText(true);
	return TextBlock;
}

UButton* UQRWidgetFactory::MakeButton(UWidgetTree* Tree, const FName Name, const FText& Label, const int32 Size)
{
	check(Tree);
	UButton* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
	Button->SetBackgroundColor(QRPanelLightColor);
	Button->SetColorAndOpacity(FLinearColor::White);
	Button->SetContent(MakeText(Tree, *FString::Printf(TEXT("%s_Label"), *Name.ToString()), Label, Size));
	return Button;
}

UBorder* UQRWidgetFactory::MakePanel(UWidgetTree* Tree, const FName Name, const FLinearColor& Color,
	const FMargin& Padding)
{
	check(Tree);
	UBorder* Border = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
	Border->SetBrushColor(Color);
	Border->SetPadding(Padding);
	return Border;
}

void UQRWidgetFactory::AddSpacedChild(UVerticalBox* Box, UWidget* Child, const float TopPadding,
	const float BottomPadding)
{
	if (Box && Child)
	{
		UVerticalBoxSlot* Slot = Box->AddChildToVerticalBox(Child);
		Slot->SetPadding(FMargin(0.0f, TopPadding, 0.0f, BottomPadding));
		Slot->SetHorizontalAlignment(HAlign_Fill);
	}
}

void UQRMainMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	BuildWidgetTree();
}

void UQRMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (StartButton)
	{
		StartButton->SetKeyboardFocus();
	}
}

FReply UQRMainMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (CreditsPanel && CreditsPanel->GetVisibility() != ESlateVisibility::Collapsed
		&& (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right))
	{
		HandleCreditsClosed();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UQRMainMenuWidget::BuildWidgetTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MainMenuRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Backdrop = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("Backdrop"),
		FLinearColor(0.006f, 0.016f, 0.027f, 1.0f), FMargin(0.0f));
	AddCanvasChild(Root, Backdrop, FAnchors(0.0f, 0.0f, 1.0f, 1.0f), FMargin(0.0f));

	UBorder* MenuFrame = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("MenuFrame"), QRPanelColor, FMargin(52.0f, 42.0f));
	AddCanvasChild(Root, MenuFrame, FAnchors(0.5f, 0.5f), FMargin(0.0f, 0.0f, 560.0f, 680.0f), FVector2D(0.5f));

	MenuPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MenuPanel"));
	MenuFrame->SetContent(MenuPanel);

	UTextBlock* Logo = UQRWidgetFactory::MakeText(WidgetTree, TEXT("Logo"), LOCTEXT("Logo", "QUARTER RUN"), 52, QRAccentColor);
	UQRWidgetFactory::AddSpacedChild(MenuPanel, Logo, 4.0f, 0.0f);
	UTextBlock* Subtitle = UQRWidgetFactory::MakeText(WidgetTree, TEXT("Subtitle"),
		LOCTEXT("Subtitle", "ARC CORE // CRYSTAL FOUNDRY"), 17, QRMutedColor);
	UQRWidgetFactory::AddSpacedChild(MenuPanel, Subtitle, 0.0f, 30.0f);

	StartButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("StartButton"), LOCTEXT("Start", "开始游戏  /  START RUN"));
	UButton* SettingsButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("SettingsButton"), LOCTEXT("Settings", "设置  /  SETTINGS"));
	UButton* CreditsButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("CreditsButton"), LOCTEXT("Credits", "制作信息  /  CREDITS"));
	UButton* QuitButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("QuitButton"), LOCTEXT("Quit", "退出  /  QUIT"));
	StartButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleStartClicked);
	SettingsButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleSettingsClicked);
	CreditsButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleCreditsClicked);
	QuitButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleQuitClicked);
	UQRWidgetFactory::AddSpacedChild(MenuPanel, StartButton);
	UQRWidgetFactory::AddSpacedChild(MenuPanel, SettingsButton);
	UQRWidgetFactory::AddSpacedChild(MenuPanel, CreditsButton);
	UQRWidgetFactory::AddSpacedChild(MenuPanel, QuitButton);

	UTextBlock* Footer = UQRWidgetFactory::MakeText(WidgetTree, TEXT("Footer"),
		LOCTEXT("Footer", "WASD / Left Stick   •   Mouse / Right Stick   •   Esc / Menu"), 14, QRMutedColor);
	UQRWidgetFactory::AddSpacedChild(MenuPanel, Footer, 26.0f, 0.0f);

	CreditsPanel = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("CreditsPanel"), QRPanelColor, FMargin(42.0f));
	AddCanvasChild(Root, CreditsPanel, FAnchors(0.5f, 0.5f), FMargin(0.0f, 0.0f, 660.0f, 430.0f), FVector2D(0.5f));
	UVerticalBox* CreditsBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CreditsBox"));
	CreditsPanel->SetContent(CreditsBox);
	UQRWidgetFactory::AddSpacedChild(CreditsBox,
		UQRWidgetFactory::MakeText(WidgetTree, TEXT("CreditsTitle"), LOCTEXT("CreditsTitle", "制作信息  /  PRODUCTION"), 34, QRAccentColor));
	UQRWidgetFactory::AddSpacedChild(CreditsBox,
		UQRWidgetFactory::MakeText(WidgetTree, TEXT("CreditsBody"),
			LOCTEXT("CreditsBody", "本 Demo 是使用 UE 5.8、Blender 5 与程序化通用资产制作的完整玩法原型。\nAll art and audio in this vertical slice are original procedural prototype assets."), 18), 18.0f, 22.0f);
	CreditsCloseButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("CreditsCloseButton"), LOCTEXT("Back", "返回  /  BACK"));
	CreditsCloseButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleCreditsClosed);
	UQRWidgetFactory::AddSpacedChild(CreditsBox, CreditsCloseButton);
	CreditsPanel->SetVisibility(ESlateVisibility::Collapsed);
}

void UQRMainMenuWidget::HandleStartClicked()
{
	if (UQRGameInstance* GameInstance = GetQuarterRunGameInstance(this))
	{
		GameInstance->StartNewRun();
	}
}

void UQRMainMenuWidget::HandleSettingsClicked()
{
	if (SettingsWidget || !GetOwningPlayer())
	{
		return;
	}
	SettingsWidget = CreateWidget<UQRSettingsWidget>(GetOwningPlayer(), UQRSettingsWidget::StaticClass());
	if (SettingsWidget)
	{
		SettingsWidget->OnClosed.AddDynamic(this, &UQRMainMenuWidget::HandleSettingsClosed);
		SettingsWidget->AddToViewport(200);
		MenuPanel->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UQRMainMenuWidget::HandleCreditsClicked()
{
	MenuPanel->SetVisibility(ESlateVisibility::Collapsed);
	CreditsPanel->SetVisibility(ESlateVisibility::Visible);
	if (CreditsCloseButton)
	{
		CreditsCloseButton->SetKeyboardFocus();
	}
}

void UQRMainMenuWidget::HandleQuitClicked()
{
	if (UQRGameInstance* GameInstance = GetQuarterRunGameInstance(this))
	{
		GameInstance->QuitGame();
	}
}

void UQRMainMenuWidget::HandleCreditsClosed()
{
	CreditsPanel->SetVisibility(ESlateVisibility::Collapsed);
	MenuPanel->SetVisibility(ESlateVisibility::Visible);
	if (StartButton)
	{
		StartButton->SetKeyboardFocus();
	}
}

void UQRMainMenuWidget::HandleSettingsClosed()
{
	SettingsWidget = nullptr;
	MenuPanel->SetVisibility(ESlateVisibility::Visible);
	if (StartButton)
	{
		StartButton->SetKeyboardFocus();
	}
}

void UQRSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	BuildWidgetTree();
}

void UQRSettingsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	PopulateFromCurrentSettings();
	if (ApplyButton)
	{
		ApplyButton->SetKeyboardFocus();
	}
}

FReply UQRSettingsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		HandleBackClicked();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

UHorizontalBox* UQRSettingsWidget::MakeSettingRow(const FText& Label, UWidget* Control)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	UTextBlock* LabelText = UQRWidgetFactory::MakeText(WidgetTree, NAME_None, Label, 17, QRMutedColor);
	LabelText->SetJustification(ETextJustify::Left);
	UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(LabelText);
	LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LabelSlot->SetHorizontalAlignment(HAlign_Left);
	LabelSlot->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* ControlSlot = Row->AddChildToHorizontalBox(Control);
	ControlSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	ControlSlot->SetHorizontalAlignment(HAlign_Fill);
	ControlSlot->SetVerticalAlignment(VAlign_Center);
	return Row;
}

void UQRSettingsWidget::BuildWidgetTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SettingsRoot"));
	WidgetTree->RootWidget = Root;
	UBorder* Backdrop = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("SettingsBackdrop"),
		FLinearColor(0.0f, 0.0f, 0.0f, 0.82f), FMargin(0.0f));
	AddCanvasChild(Root, Backdrop, FAnchors(0.0f, 0.0f, 1.0f, 1.0f), FMargin(0.0f));
	UBorder* Frame = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("SettingsFrame"), QRPanelColor, FMargin(40.0f, 30.0f));
	AddCanvasChild(Root, Frame, FAnchors(0.5f, 0.5f), FMargin(0.0f, 0.0f, 780.0f, 790.0f), FVector2D(0.5f));
	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SettingsContent"));
	Frame->SetContent(Content);
	UQRWidgetFactory::AddSpacedChild(Content,
		UQRWidgetFactory::MakeText(WidgetTree, TEXT("SettingsTitle"), LOCTEXT("SettingsTitle", "设置  /  SETTINGS"), 34, QRAccentColor), 0.0f, 18.0f);

	ResolutionCombo = WidgetTree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), TEXT("ResolutionCombo"));
	for (const TCHAR* Resolution : {TEXT("1280x720"), TEXT("1600x900"), TEXT("1920x1080"), TEXT("2560x1440")})
	{
		ResolutionCombo->AddOption(Resolution);
	}
	WindowModeCombo = WidgetTree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), TEXT("WindowModeCombo"));
	WindowModeCombo->AddOption(TEXT("Windowed"));
	WindowModeCombo->AddOption(TEXT("Borderless"));
	WindowModeCombo->AddOption(TEXT("Fullscreen"));
	QualityCombo = WidgetTree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), TEXT("QualityCombo"));
	QualityCombo->AddOption(TEXT("Low"));
	QualityCombo->AddOption(TEXT("Medium"));
	QualityCombo->AddOption(TEXT("High"));
	QualityCombo->AddOption(TEXT("Epic"));
	VSyncCheckBox = WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), TEXT("VSyncCheckBox"));
	UQRWidgetFactory::AddSpacedChild(Content, MakeSettingRow(LOCTEXT("Resolution", "分辨率  /  Resolution"), ResolutionCombo));
	UQRWidgetFactory::AddSpacedChild(Content, MakeSettingRow(LOCTEXT("WindowMode", "窗口模式  /  Window Mode"), WindowModeCombo));
	UQRWidgetFactory::AddSpacedChild(Content, MakeSettingRow(LOCTEXT("VSync", "垂直同步  /  VSync"), VSyncCheckBox));
	UQRWidgetFactory::AddSpacedChild(Content, MakeSettingRow(LOCTEXT("Quality", "画质  /  Quality"), QualityCombo));

	auto MakeVolumeControl = [this](const FName SliderName, USlider*& OutSlider, UTextBlock*& OutValueText)
	{
		UHorizontalBox* Control = WidgetTree->ConstructWidget<UHorizontalBox>();
		OutSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass(), SliderName);
		OutSlider->SetMinValue(0.0f);
		OutSlider->SetMaxValue(1.0f);
		OutSlider->SetStepSize(0.01f);
		UHorizontalBoxSlot* SliderSlot = Control->AddChildToHorizontalBox(OutSlider);
		SliderSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		SliderSlot->SetPadding(FMargin(0.0f, 0.0f, 12.0f, 0.0f));
		OutValueText = UQRWidgetFactory::MakeText(WidgetTree, NAME_None, FText::FromString(TEXT("100%")), 16);
		UHorizontalBoxSlot* ValueSlot = Control->AddChildToHorizontalBox(OutValueText);
		ValueSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		return Control;
	};

	USlider* MasterRaw = nullptr;
	USlider* MusicRaw = nullptr;
	USlider* SFXRaw = nullptr;
	UTextBlock* MasterTextRaw = nullptr;
	UTextBlock* MusicTextRaw = nullptr;
	UTextBlock* SFXTextRaw = nullptr;
	UHorizontalBox* MasterControl = MakeVolumeControl(TEXT("MasterSlider"), MasterRaw, MasterTextRaw);
	UHorizontalBox* MusicControl = MakeVolumeControl(TEXT("MusicSlider"), MusicRaw, MusicTextRaw);
	UHorizontalBox* SFXControl = MakeVolumeControl(TEXT("SFXSlider"), SFXRaw, SFXTextRaw);
	MasterSlider = MasterRaw;
	MusicSlider = MusicRaw;
	SFXSlider = SFXRaw;
	MasterValueText = MasterTextRaw;
	MusicValueText = MusicTextRaw;
	SFXValueText = SFXTextRaw;
	UQRWidgetFactory::AddSpacedChild(Content, MakeSettingRow(LOCTEXT("MasterVolume", "总音量  /  Master"), MasterControl), 14.0f, 6.0f);
	UQRWidgetFactory::AddSpacedChild(Content, MakeSettingRow(LOCTEXT("MusicVolume", "音乐  /  Music"), MusicControl));
	UQRWidgetFactory::AddSpacedChild(Content, MakeSettingRow(LOCTEXT("SFXVolume", "音效  /  SFX"), SFXControl));

	MasterSlider->OnValueChanged.AddDynamic(this, &UQRSettingsWidget::HandleMasterVolumeChanged);
	MusicSlider->OnValueChanged.AddDynamic(this, &UQRSettingsWidget::HandleMusicVolumeChanged);
	SFXSlider->OnValueChanged.AddDynamic(this, &UQRSettingsWidget::HandleSFXVolumeChanged);

	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SettingsButtons"));
	ApplyButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("ApplyButton"), LOCTEXT("Apply", "应用  /  APPLY"), 18);
	UButton* DefaultsButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("DefaultsButton"), LOCTEXT("Defaults", "恢复默认  /  DEFAULTS"), 18);
	UButton* BackButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("SettingsBackButton"), LOCTEXT("SettingsBack", "返回  /  BACK"), 18);
	ApplyButton->OnClicked.AddDynamic(this, &UQRSettingsWidget::HandleApplyClicked);
	DefaultsButton->OnClicked.AddDynamic(this, &UQRSettingsWidget::HandleDefaultsClicked);
	BackButton->OnClicked.AddDynamic(this, &UQRSettingsWidget::HandleBackClicked);
	for (UButton* Button : {ApplyButton.Get(), DefaultsButton, BackButton})
	{
		UHorizontalBoxSlot* ButtonSlot = Buttons->AddChildToHorizontalBox(Button);
		ButtonSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ButtonSlot->SetPadding(FMargin(5.0f));
	}
	UQRWidgetFactory::AddSpacedChild(Content, Buttons, 24.0f, 0.0f);
}

void UQRSettingsWidget::PopulateFromCurrentSettings()
{
	bPopulating = true;
	if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->LoadSettings(false);
		const FIntPoint Resolution = Settings->GetScreenResolution();
		const FString ResolutionOption = FString::Printf(TEXT("%dx%d"), Resolution.X, Resolution.Y);
		if (ResolutionCombo->FindOptionIndex(ResolutionOption) == INDEX_NONE)
		{
			ResolutionCombo->AddOption(ResolutionOption);
		}
		ResolutionCombo->SetSelectedOption(ResolutionOption);
		switch (Settings->GetFullscreenMode())
		{
		case EWindowMode::Fullscreen:
			WindowModeCombo->SetSelectedOption(TEXT("Fullscreen"));
			break;
		case EWindowMode::WindowedFullscreen:
			WindowModeCombo->SetSelectedOption(TEXT("Borderless"));
			break;
		default:
			WindowModeCombo->SetSelectedOption(TEXT("Windowed"));
			break;
		}
		VSyncCheckBox->SetIsChecked(Settings->IsVSyncEnabled());
		const int32 Quality = FMath::Clamp(Settings->GetOverallScalabilityLevel(), 0, 3);
		QualityCombo->SetSelectedOption(Quality == 0 ? TEXT("Low") : Quality == 1 ? TEXT("Medium") : Quality == 2 ? TEXT("High") : TEXT("Epic"));
	}

	if (const UQRGameInstance* GameInstance = GetQuarterRunGameInstance(this))
	{
		MasterSlider->SetValue(GameInstance->GetMasterVolume());
		MusicSlider->SetValue(GameInstance->GetMusicVolume());
		SFXSlider->SetValue(GameInstance->GetSFXVolume());
	}
	HandleMasterVolumeChanged(MasterSlider->GetValue());
	HandleMusicVolumeChanged(MusicSlider->GetValue());
	HandleSFXVolumeChanged(SFXSlider->GetValue());
	bPopulating = false;
}

void UQRSettingsWidget::HandleApplyClicked()
{
	if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
	{
		FString WidthString;
		FString HeightString;
		if (ResolutionCombo->GetSelectedOption().Split(TEXT("x"), &WidthString, &HeightString))
		{
			Settings->SetScreenResolution(FIntPoint(FCString::Atoi(*WidthString), FCString::Atoi(*HeightString)));
		}
		const FString Mode = WindowModeCombo->GetSelectedOption();
		Settings->SetFullscreenMode(Mode == TEXT("Fullscreen") ? EWindowMode::Fullscreen :
			Mode == TEXT("Borderless") ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
		Settings->SetVSyncEnabled(VSyncCheckBox->IsChecked());
		const FString Quality = QualityCombo->GetSelectedOption();
		Settings->SetOverallScalabilityLevel(Quality == TEXT("Low") ? 0 : Quality == TEXT("Medium") ? 1 : Quality == TEXT("High") ? 2 : 3);
		Settings->ApplySettings(false);
		Settings->SaveSettings();
	}
	ApplyVolumeValues();
}

void UQRSettingsWidget::HandleDefaultsClicked()
{
	if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->SetToDefaults();
		Settings->ApplySettings(false);
		Settings->SaveSettings();
	}
	if (UQRGameInstance* GameInstance = GetQuarterRunGameInstance(this))
	{
		GameInstance->ApplyAndSaveVolumes(1.0f, 0.8f, 0.9f);
	}
	PopulateFromCurrentSettings();
}

void UQRSettingsWidget::HandleBackClicked()
{
	if (bClosing)
	{
		return;
	}
	bClosing = true;
	OnClosed.Broadcast();
	RemoveFromParent();
}

void UQRSettingsWidget::ApplyVolumeValues()
{
	if (UQRGameInstance* GameInstance = GetQuarterRunGameInstance(this))
	{
		GameInstance->ApplyAndSaveVolumes(MasterSlider->GetValue(), MusicSlider->GetValue(), SFXSlider->GetValue());
	}
}

void UQRSettingsWidget::HandleMasterVolumeChanged(const float Value)
{
	if (MasterValueText)
	{
		MasterValueText->SetText(FText::AsPercent(Value));
	}
	if (!bPopulating)
	{
		ApplyVolumeValues();
	}
}

void UQRSettingsWidget::HandleMusicVolumeChanged(const float Value)
{
	if (MusicValueText)
	{
		MusicValueText->SetText(FText::AsPercent(Value));
	}
	if (!bPopulating)
	{
		ApplyVolumeValues();
	}
}

void UQRSettingsWidget::HandleSFXVolumeChanged(const float Value)
{
	if (SFXValueText)
	{
		SFXValueText->SetText(FText::AsPercent(Value));
	}
	if (!bPopulating)
	{
		ApplyVolumeValues();
	}
}

void UQRHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildWidgetTree();
}

void UQRHUDWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HintTimerHandle);
	}
	Super::NativeDestruct();
}

void UQRHUDWidget::BuildWidgetTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HUDRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* WavePanel = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("WavePanel"), QRPanelColor, FMargin(18.0f, 8.0f));
	WaveText = UQRWidgetFactory::MakeText(WidgetTree, TEXT("WaveText"), LOCTEXT("InitializingWave", "铸造厂接入中  /  FOUNDRY LINK"), 18, QRAccentColor);
	WavePanel->SetContent(WaveText);
	AddCanvasChild(Root, WavePanel, FAnchors(0.5f, 0.0f), FMargin(0.0f, 18.0f, 600.0f, 46.0f), FVector2D(0.5f, 0.0f));

	BossPanel = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("BossPanel"), QRPanelColor, FMargin(16.0f, 8.0f));
	UVerticalBox* BossBox = WidgetTree->ConstructWidget<UVerticalBox>();
	BossPanel->SetContent(BossBox);
	BossNameText = UQRWidgetFactory::MakeText(WidgetTree, TEXT("BossName"), LOCTEXT("BossName", "CHRONO WARDEN"), 16, QRAccentColor);
	BossHealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BossHealthBar"));
	BossHealthBar->SetFillColorAndOpacity(FLinearColor(0.95f, 0.12f, 0.28f, 1.0f));
	UQRWidgetFactory::AddSpacedChild(BossBox, BossNameText, 0.0f, 4.0f);
	UQRWidgetFactory::AddSpacedChild(BossBox, BossHealthBar, 0.0f, 0.0f);
	AddCanvasChild(Root, BossPanel, FAnchors(0.5f, 0.0f), FMargin(0.0f, 72.0f, 720.0f, 62.0f), FVector2D(0.5f, 0.0f));
	BossPanel->SetVisibility(ESlateVisibility::Collapsed);

	UBorder* HealthPanel = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("HealthPanel"), QRPanelColor, FMargin(14.0f));
	UVerticalBox* HealthBox = WidgetTree->ConstructWidget<UVerticalBox>();
	HealthPanel->SetContent(HealthBox);
	HealthText = UQRWidgetFactory::MakeText(WidgetTree, TEXT("HealthText"), FText::FromString(TEXT("CORE  100 / 100")), 17);
	HealthText->SetJustification(ETextJustify::Left);
	HealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("HealthBar"));
	HealthBar->SetFillColorAndOpacity(FLinearColor(0.05f, 0.9f, 0.75f, 1.0f));
	UQRWidgetFactory::AddSpacedChild(HealthBox, HealthText, 0.0f, 5.0f);
	UQRWidgetFactory::AddSpacedChild(HealthBox, HealthBar, 0.0f, 0.0f);
	AddCanvasChild(Root, HealthPanel, FAnchors(0.0f, 1.0f), FMargin(28.0f, -112.0f, 360.0f, 84.0f));

	UBorder* ExperiencePanel = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("ExperiencePanel"), QRPanelColor, FMargin(14.0f));
	UVerticalBox* ExperienceBox = WidgetTree->ConstructWidget<UVerticalBox>();
	ExperiencePanel->SetContent(ExperienceBox);
	ExperienceText = UQRWidgetFactory::MakeText(WidgetTree, TEXT("ExperienceText"), FText::FromString(TEXT("LEVEL 1  //  XP 0")), 16);
	ExperienceBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("ExperienceBar"));
	ExperienceBar->SetFillColorAndOpacity(QRAccentColor);
	UQRWidgetFactory::AddSpacedChild(ExperienceBox, ExperienceText, 0.0f, 5.0f);
	UQRWidgetFactory::AddSpacedChild(ExperienceBox, ExperienceBar, 0.0f, 0.0f);
	AddCanvasChild(Root, ExperiencePanel, FAnchors(0.5f, 1.0f), FMargin(0.0f, -102.0f, 500.0f, 74.0f), FVector2D(0.5f, 0.0f));

	UBorder* CooldownPanel = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("CooldownPanel"), QRPanelColor, FMargin(14.0f));
	CooldownText = UQRWidgetFactory::MakeText(WidgetTree, TEXT("CooldownText"),
		LOCTEXT("CooldownReady", "冲刺 READY   |   冲击波 READY\nDASH [SPACE]   •   PULSE [Q]"), 16);
	CooldownText->SetJustification(ETextJustify::Right);
	CooldownPanel->SetContent(CooldownText);
	AddCanvasChild(Root, CooldownPanel, FAnchors(1.0f, 1.0f), FMargin(-388.0f, -112.0f, 360.0f, 84.0f));

	HintText = UQRWidgetFactory::MakeText(WidgetTree, TEXT("HintText"), FText::GetEmpty(), 21, QRAccentColor);
	AddCanvasChild(Root, HintText, FAnchors(0.5f, 0.72f), FMargin(0.0f, 0.0f, 760.0f, 80.0f), FVector2D(0.5f));
	HintText->SetVisibility(ESlateVisibility::Collapsed);
}

void UQRHUDWidget::SetHealth(const float Current, const float Maximum)
{
	const float SafeMaximum = FMath::Max(1.0f, Maximum);
	HealthBar->SetPercent(FMath::Clamp(Current / SafeMaximum, 0.0f, 1.0f));
	HealthText->SetText(FText::FromString(FString::Printf(TEXT("CORE  %d / %d"), FMath::CeilToInt(Current), FMath::CeilToInt(Maximum))));
}

void UQRHUDWidget::SetExperience(const int32 Experience, const int32 Level)
{
	const int32 Requirement = Level == 1 ? 20 : Level == 2 ? 45 : Level == 3 ? 80 : 1;
	ExperienceBar->SetPercent(FMath::Clamp(static_cast<float>(Experience) / Requirement, 0.0f, 1.0f));
	ExperienceText->SetText(FText::FromString(FString::Printf(TEXT("LEVEL %d  //  XP %d / %d"), Level, Experience, Requirement)));
}

void UQRHUDWidget::SetCooldowns(const float DashRemaining, const float PulseRemaining)
{
	const FString Dash = DashRemaining <= KINDA_SMALL_NUMBER ? TEXT("READY") : FString::Printf(TEXT("%.1fs"), DashRemaining);
	const FString Pulse = PulseRemaining <= KINDA_SMALL_NUMBER ? TEXT("READY") : FString::Printf(TEXT("%.1fs"), PulseRemaining);
	CooldownText->SetText(FText::FromString(FString::Printf(TEXT("冲刺 %s   |   冲击波 %s\nDASH [SPACE]   •   PULSE [Q]"), *Dash, *Pulse)));
}

void UQRHUDWidget::SetWaveStatus(const FText& Segment, const int32 WaveIndex, const int32 RemainingEnemies)
{
	WaveText->SetText(FText::Format(LOCTEXT("WaveFormat", "{0}   //   WAVE {1}   //   剩余 {2}"),
		Segment, FText::AsNumber(WaveIndex), FText::AsNumber(RemainingEnemies)));
}

void UQRHUDWidget::SetBossHealth(const FText& BossName, const float Current, const float Maximum, const bool bVisible)
{
	BossPanel->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	BossNameText->SetText(BossName);
	BossHealthBar->SetPercent(FMath::Clamp(Current / FMath::Max(1.0f, Maximum), 0.0f, 1.0f));
}

void UQRHUDWidget::ShowHint(const FText& Hint, const float Duration)
{
	HintText->SetText(Hint);
	HintText->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HintTimerHandle);
		if (Duration > 0.0f)
		{
			World->GetTimerManager().SetTimer(HintTimerHandle, this, &UQRHUDWidget::HideHint, Duration, false);
		}
	}
}

void UQRHUDWidget::HideHint()
{
	if (HintText)
	{
		HintText->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UQRUpgradeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	BuildWidgetTree();
}

void UQRUpgradeWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshChoiceVisuals();
	SetKeyboardFocus();
}

void UQRUpgradeWidget::BuildWidgetTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("UpgradeRoot"));
	WidgetTree->RootWidget = Root;
	UBorder* Backdrop = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("UpgradeBackdrop"), FLinearColor(0.0f, 0.0f, 0.0f, 0.76f), FMargin(0.0f));
	AddCanvasChild(Root, Backdrop, FAnchors(0.0f, 0.0f, 1.0f, 1.0f), FMargin(0.0f));
	UBorder* Frame = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("UpgradeFrame"), QRPanelColor, FMargin(34.0f));
	AddCanvasChild(Root, Frame, FAnchors(0.5f, 0.5f), FMargin(0.0f, 0.0f, 1320.0f, 630.0f), FVector2D(0.5f));
	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	Frame->SetContent(Content);
	UQRWidgetFactory::AddSpacedChild(Content,
		UQRWidgetFactory::MakeText(WidgetTree, TEXT("UpgradeTitle"), LOCTEXT("UpgradeTitle", "选择共振升级  /  SELECT RESONANCE"), 34, QRAccentColor), 0.0f, 18.0f);
	UHorizontalBox* Cards = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("UpgradeCards"));
	UQRWidgetFactory::AddSpacedChild(Content, Cards, 0.0f, 0.0f);

	for (int32 Index = 0; Index < 3; ++Index)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), *FString::Printf(TEXT("UpgradeChoice%d"), Index + 1));
		UVerticalBox* Card = WidgetTree->ConstructWidget<UVerticalBox>();
		Button->SetContent(Card);
		UImage* Icon = WidgetTree->ConstructWidget<UImage>();
		Icon->SetDesiredSizeOverride(FVector2D(84.0f));
		Icon->SetColorAndOpacity(Index == 0 ? QRAccentColor : Index == 1 ? FLinearColor(0.95f, 0.35f, 0.7f) : FLinearColor(1.0f, 0.72f, 0.15f));
		UTextBlock* NameText = UQRWidgetFactory::MakeText(WidgetTree, NAME_None, FText::FromString(TEXT("UPGRADE")), 23, QRAccentColor);
		UTextBlock* LevelText = UQRWidgetFactory::MakeText(WidgetTree, NAME_None, FText::FromString(TEXT("LEVEL 1")), 15, QRMutedColor);
		UTextBlock* DescriptionText = UQRWidgetFactory::MakeText(WidgetTree, NAME_None, FText::GetEmpty(), 17);
		UQRWidgetFactory::AddSpacedChild(Card, Icon, 10.0f, 15.0f);
		UQRWidgetFactory::AddSpacedChild(Card, NameText, 0.0f, 5.0f);
		UQRWidgetFactory::AddSpacedChild(Card, LevelText, 0.0f, 16.0f);
		UQRWidgetFactory::AddSpacedChild(Card, DescriptionText, 0.0f, 12.0f);
		UTextBlock* KeyHint = UQRWidgetFactory::MakeText(WidgetTree, NAME_None,
			FText::FromString(FString::Printf(TEXT("[%d]"), Index + 1)), 22, QRAccentColor);
		UQRWidgetFactory::AddSpacedChild(Card, KeyHint, 16.0f, 4.0f);
		UHorizontalBoxSlot* CardSlot = Cards->AddChildToHorizontalBox(Button);
		CardSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CardSlot->SetPadding(FMargin(8.0f));
		ChoiceButtons.Add(Button);
		ChoiceNameTexts.Add(NameText);
		ChoiceLevelTexts.Add(LevelText);
		ChoiceDescriptionTexts.Add(DescriptionText);
	}
	ChoiceButtons[0]->OnClicked.AddDynamic(this, &UQRUpgradeWidget::HandleChoiceOne);
	ChoiceButtons[1]->OnClicked.AddDynamic(this, &UQRUpgradeWidget::HandleChoiceTwo);
	ChoiceButtons[2]->OnClicked.AddDynamic(this, &UQRUpgradeWidget::HandleChoiceThree);
}

void UQRUpgradeWidget::ConfigureChoices(const TArray<EQRUpgradeId>& InChoices)
{
	Choices = InChoices;
	if (Choices.Num() > 3)
	{
		Choices.SetNum(3);
	}
	SelectedIndex = 0;
	bChoiceCommitted = false;
	AQRPlayerPawn* PlayerPawn = GetOwningPlayer() ? Cast<AQRPlayerPawn>(GetOwningPlayer()->GetPawn()) : nullptr;
	for (int32 Index = 0; Index < ChoiceButtons.Num(); ++Index)
	{
		const bool bHasChoice = Choices.IsValidIndex(Index);
		ChoiceButtons[Index]->SetVisibility(bHasChoice ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (bHasChoice)
		{
			const EQRUpgradeId UpgradeId = Choices[Index];
			ChoiceNameTexts[Index]->SetText(GetUpgradeName(UpgradeId));
			ChoiceDescriptionTexts[Index]->SetText(GetUpgradeDescription(UpgradeId));
			const int32 CurrentLevel = PlayerPawn ? PlayerPawn->GetUpgradeLevel(UpgradeId) : 0;
			ChoiceLevelTexts[Index]->SetText(FText::FromString(FString::Printf(TEXT("LEVEL %d  →  %d"), CurrentLevel, CurrentLevel + 1)));
		}
	}
	RefreshChoiceVisuals();
}

FReply UQRUpgradeWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::One)
	{
		SelectChoice(0);
		return FReply::Handled();
	}
	if (Key == EKeys::Two)
	{
		SelectChoice(1);
		return FReply::Handled();
	}
	if (Key == EKeys::Three)
	{
		SelectChoice(2);
		return FReply::Handled();
	}
	if (Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left)
	{
		MoveSelection(-1);
		return FReply::Handled();
	}
	if (Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right)
	{
		MoveSelection(1);
		return FReply::Handled();
	}
	if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		ConfirmSelection();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UQRUpgradeWidget::SelectChoice(const int32 Index)
{
	if (Choices.IsValidIndex(Index))
	{
		SelectedIndex = Index;
		RefreshChoiceVisuals();
		ConfirmSelection();
	}
}

void UQRUpgradeWidget::MoveSelection(const int32 Direction)
{
	if (Choices.IsEmpty())
	{
		return;
	}
	SelectedIndex = (SelectedIndex + Direction + Choices.Num()) % Choices.Num();
	RefreshChoiceVisuals();
}

void UQRUpgradeWidget::ConfirmSelection()
{
	if (bChoiceCommitted || !Choices.IsValidIndex(SelectedIndex))
	{
		return;
	}
	bChoiceCommitted = true;
	OnUpgradeChosen.Broadcast(Choices[SelectedIndex]);
}

void UQRUpgradeWidget::RefreshChoiceVisuals()
{
	for (int32 Index = 0; Index < ChoiceButtons.Num(); ++Index)
	{
		ChoiceButtons[Index]->SetBackgroundColor(Index == SelectedIndex ? QRAccentColor : QRPanelLightColor);
	}
	if (ChoiceButtons.IsValidIndex(SelectedIndex) && IsConstructed())
	{
		ChoiceButtons[SelectedIndex]->SetKeyboardFocus();
	}
}

FText UQRUpgradeWidget::GetUpgradeName(const EQRUpgradeId UpgradeId)
{
	if (const UEnum* Enum = StaticEnum<EQRUpgradeId>())
	{
		return Enum->GetDisplayNameTextByValue(static_cast<int64>(UpgradeId));
	}
	return LOCTEXT("UnknownUpgrade", "Unknown Resonance");
}

FText UQRUpgradeWidget::GetUpgradeDescription(const EQRUpgradeId UpgradeId)
{
	switch (UpgradeId)
	{
	case EQRUpgradeId::UPG_DAMAGE: return LOCTEXT("DamageDesc", "提高脉冲弹伤害。  Increase projectile damage.");
	case EQRUpgradeId::UPG_FIRE_RATE: return LOCTEXT("FireRateDesc", "缩短连续射击间隔。  Fire more rapidly.");
	case EQRUpgradeId::UPG_PIERCE: return LOCTEXT("PierceDesc", "投射物穿透额外目标。  Pierce another target.");
	case EQRUpgradeId::UPG_SPLIT: return LOCTEXT("SplitDesc", "命中时分裂次级脉冲。  Split on impact.");
	case EQRUpgradeId::UPG_CRIT: return LOCTEXT("CritDesc", "提高暴击概率。  Increase critical chance.");
	case EQRUpgradeId::UPG_DASH_CD: return LOCTEXT("DashCdDesc", "冲刺冷却更快。  Reduce dash cooldown.");
	case EQRUpgradeId::UPG_DASH_BLAST: return LOCTEXT("DashBlastDesc", "冲刺路径释放破坏波。  Dash leaves a blast.");
	case EQRUpgradeId::UPG_PULSE_CD: return LOCTEXT("PulseCdDesc", "冲击波更快充能。  Reduce pulse cooldown.");
	case EQRUpgradeId::UPG_MAX_HP: return LOCTEXT("HpDesc", "扩充核心结构上限。  Increase maximum health.");
	case EQRUpgradeId::UPG_MAGNET: return LOCTEXT("MagnetDesc", "扩大碎片吸附范围。  Increase pickup radius.");
	case EQRUpgradeId::UPG_PROJECTILE_SIZE: return LOCTEXT("SizeDesc", "扩大投射物体积。  Increase projectile size.");
	case EQRUpgradeId::UPG_MOVE_SPEED: return LOCTEXT("SpeedDesc", "提高移动速度。  Increase movement speed.");
	default: return FText::GetEmpty();
	}
}

void UQRUpgradeWidget::HandleChoiceOne() { SelectChoice(0); }
void UQRUpgradeWidget::HandleChoiceTwo() { SelectChoice(1); }
void UQRUpgradeWidget::HandleChoiceThree() { SelectChoice(2); }

void UQRPauseWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildWidgetTree();
}

void UQRPauseWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (ResumeButton)
	{
		ResumeButton->SetKeyboardFocus();
	}
}

void UQRPauseWidget::NativeDestruct()
{
	if (SettingsWidget)
	{
		SettingsWidget->RemoveFromParent();
		SettingsWidget = nullptr;
	}
	Super::NativeDestruct();
}

void UQRPauseWidget::BuildWidgetTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PauseRoot"));
	WidgetTree->RootWidget = Root;
	UBorder* Backdrop = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("PauseBackdrop"), FLinearColor(0.0f, 0.0f, 0.0f, 0.72f), FMargin(0.0f));
	AddCanvasChild(Root, Backdrop, FAnchors(0.0f, 0.0f, 1.0f, 1.0f), FMargin(0.0f));
	UBorder* Frame = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("PauseFrame"), QRPanelColor, FMargin(42.0f));
	AddCanvasChild(Root, Frame, FAnchors(0.5f, 0.5f), FMargin(0.0f, 0.0f, 520.0f, 590.0f), FVector2D(0.5f));
	PausePanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PausePanel"));
	Frame->SetContent(PausePanel);
	UQRWidgetFactory::AddSpacedChild(PausePanel,
		UQRWidgetFactory::MakeText(WidgetTree, TEXT("PauseTitle"), LOCTEXT("Paused", "系统暂停  /  PAUSED"), 36, QRAccentColor), 0.0f, 24.0f);
	ResumeButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("ResumeButton"), LOCTEXT("Resume", "继续  /  RESUME"));
	UButton* SettingsButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("PauseSettingsButton"), LOCTEXT("PauseSettings", "设置  /  SETTINGS"));
	UButton* RestartButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("PauseRestartButton"), LOCTEXT("PauseRestart", "重新开始  /  RESTART"));
	UButton* MenuButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("PauseMenuButton"), LOCTEXT("PauseMenu", "返回主菜单  /  MAIN MENU"));
	ResumeButton->OnClicked.AddDynamic(this, &UQRPauseWidget::HandleResumeClicked);
	SettingsButton->OnClicked.AddDynamic(this, &UQRPauseWidget::HandleSettingsClicked);
	RestartButton->OnClicked.AddDynamic(this, &UQRPauseWidget::HandleRestartClicked);
	MenuButton->OnClicked.AddDynamic(this, &UQRPauseWidget::HandleMenuClicked);
	for (UButton* Button : {ResumeButton.Get(), SettingsButton, RestartButton, MenuButton})
	{
		UQRWidgetFactory::AddSpacedChild(PausePanel, Button);
	}
}

void UQRPauseWidget::HandleResumeClicked()
{
	if (AQRGameMode* GameMode = GetQuarterRunGameMode(this))
	{
		GameMode->SetRunPaused(false);
	}
}

void UQRPauseWidget::HandleSettingsClicked()
{
	if (SettingsWidget || !GetOwningPlayer())
	{
		return;
	}
	SettingsWidget = CreateWidget<UQRSettingsWidget>(GetOwningPlayer(), UQRSettingsWidget::StaticClass());
	if (SettingsWidget)
	{
		PausePanel->SetVisibility(ESlateVisibility::Collapsed);
		SettingsWidget->OnClosed.AddDynamic(this, &UQRPauseWidget::HandleSettingsClosed);
		SettingsWidget->AddToViewport(400);
	}
}

void UQRPauseWidget::HandleRestartClicked()
{
	if (AQRGameMode* GameMode = GetQuarterRunGameMode(this))
	{
		GameMode->SetRunPaused(false);
	}
	if (UQRGameInstance* GameInstance = GetQuarterRunGameInstance(this))
	{
		GameInstance->RestartRun();
	}
}

void UQRPauseWidget::HandleMenuClicked()
{
	if (AQRGameMode* GameMode = GetQuarterRunGameMode(this))
	{
		GameMode->SetRunPaused(false);
	}
	if (UQRGameInstance* GameInstance = GetQuarterRunGameInstance(this))
	{
		GameInstance->ReturnToMainMenu();
	}
}

void UQRPauseWidget::HandleSettingsClosed()
{
	SettingsWidget = nullptr;
	PausePanel->SetVisibility(ESlateVisibility::Visible);
	if (ResumeButton)
	{
		ResumeButton->SetKeyboardFocus();
	}
}

void UQRResultWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildWidgetTree();
}

void UQRResultWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (RestartButton)
	{
		RestartButton->SetKeyboardFocus();
	}
}

void UQRResultWidget::BuildWidgetTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ResultRoot"));
	WidgetTree->RootWidget = Root;
	UBorder* Backdrop = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("ResultBackdrop"), FLinearColor(0.0f, 0.0f, 0.0f, 0.84f), FMargin(0.0f));
	AddCanvasChild(Root, Backdrop, FAnchors(0.0f, 0.0f, 1.0f, 1.0f), FMargin(0.0f));
	UBorder* Frame = UQRWidgetFactory::MakePanel(WidgetTree, TEXT("ResultFrame"), QRPanelColor, FMargin(46.0f));
	AddCanvasChild(Root, Frame, FAnchors(0.5f, 0.5f), FMargin(0.0f, 0.0f, 720.0f, 650.0f), FVector2D(0.5f));
	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	Frame->SetContent(Content);
	ResultTitleText = UQRWidgetFactory::MakeText(WidgetTree, TEXT("ResultTitle"), FText::GetEmpty(), 36, QRAccentColor);
	StatisticsText = UQRWidgetFactory::MakeText(WidgetTree, TEXT("StatisticsText"), FText::GetEmpty(), 18);
	RestartButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("ResultRestartButton"), LOCTEXT("ChallengeAgain", "再次挑战  /  CHALLENGE AGAIN"));
	UButton* MenuButton = UQRWidgetFactory::MakeButton(WidgetTree, TEXT("ResultMenuButton"), LOCTEXT("ResultMenu", "返回主菜单  /  MAIN MENU"));
	RestartButton->OnClicked.AddDynamic(this, &UQRResultWidget::HandleRestartClicked);
	MenuButton->OnClicked.AddDynamic(this, &UQRResultWidget::HandleMenuClicked);
	UQRWidgetFactory::AddSpacedChild(Content, ResultTitleText, 0.0f, 24.0f);
	UQRWidgetFactory::AddSpacedChild(Content, StatisticsText, 8.0f, 28.0f);
	UQRWidgetFactory::AddSpacedChild(Content, RestartButton);
	UQRWidgetFactory::AddSpacedChild(Content, MenuButton);
}

void UQRResultWidget::ConfigureResult(const bool bVictory, const float ElapsedSeconds, const int32 Kills,
	const float DamageTaken, const TArray<FString>& Upgrades)
{
	bConfigured = true;
	ResultTitleText->SetText(bVictory ? LOCTEXT("VictoryTitle", "铸造核心已关闭") : LOCTEXT("DefeatTitle", "系统失稳"));
	FString Statistics = FString::Printf(TEXT("%s  %s\n%s  %d"),
		*LOCTEXT("SurvivalTime", "存活时间  /  TIME").ToString(), *FormatSeconds(ElapsedSeconds).ToString(),
		*LOCTEXT("KillCount", "击杀数  /  KILLS").ToString(), Kills);
	if (bVictory)
	{
		Statistics += FString::Printf(TEXT("\n%s  %.0f"), *LOCTEXT("DamageTaken", "受到伤害  /  DAMAGE TAKEN").ToString(), DamageTaken);
		if (!Upgrades.IsEmpty())
		{
			Statistics += TEXT("\n\n") + LOCTEXT("UpgradeList", "升级列表  /  UPGRADES").ToString() + TEXT("\n• ") + FString::Join(Upgrades, TEXT("\n• "));
		}
	}
	StatisticsText->SetText(FText::FromString(Statistics));
}

void UQRResultWidget::HandleRestartClicked()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
		UGameplayStatics::SetGamePaused(World, false);
	}
	if (UQRGameInstance* GameInstance = GetQuarterRunGameInstance(this))
	{
		GameInstance->RestartRun();
	}
}

void UQRResultWidget::HandleMenuClicked()
{
	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::SetGamePaused(World, false);
	}
	if (UQRGameInstance* GameInstance = GetQuarterRunGameInstance(this))
	{
		GameInstance->ReturnToMainMenu();
	}
}

#undef LOCTEXT_NAMESPACE
