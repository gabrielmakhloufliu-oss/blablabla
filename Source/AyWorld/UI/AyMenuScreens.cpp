#include "UI/AyMenuScreens.h"

#include "UI/AyUserSettings.h"
#include "AyWorldPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Components/AudioComponent.h"
#include "MediaPlayer.h"
#include "MediaSource.h"

void UAyOptionsWidget::NativeConstruct()
{
	if (ButtonNames.Num() == 0) { ButtonNames = { TEXT("Btn_Retour") }; }
	Super::NativeConstruct();
	UAyUserSettings* S = UAyUserSettings::GetAySettings();
	if (!WidgetTree) return;
	SldSensitivity = Cast<USlider>(WidgetTree->FindWidget(TEXT("Sld_Sensibilite")));
	SldFOV = Cast<USlider>(WidgetTree->FindWidget(TEXT("Sld_FOV")));
	SldVolume = Cast<USlider>(WidgetTree->FindWidget(TEXT("Sld_Volume")));
	ChkHeadBob = Cast<UCheckBox>(WidgetTree->FindWidget(TEXT("Chk_HeadBob")));
	CmbQuality = Cast<UComboBoxString>(WidgetTree->FindWidget(TEXT("Cmb_Qualite")));
	if (SldSensitivity)
	{
		SldSensitivity->SetMinValue(0.2f); SldSensitivity->SetMaxValue(3.f);
		SldSensitivity->SetValue(S ? S->MouseSensitivity : 1.f);
		SldSensitivity->OnValueChanged.RemoveAll(this);
		SldSensitivity->OnValueChanged.AddDynamic(this, &UAyOptionsWidget::OnSensitivityChanged);
	}
	if (SldFOV)
	{
		SldFOV->SetMinValue(60.f); SldFOV->SetMaxValue(110.f); SldFOV->SetStepSize(1.f);
		SldFOV->SetValue(S ? S->FieldOfView : 85.f);
		SldFOV->OnValueChanged.RemoveAll(this);
		SldFOV->OnValueChanged.AddDynamic(this, &UAyOptionsWidget::OnFOVChanged);
	}
	if (SldVolume)
	{
		SldVolume->SetMinValue(0.f); SldVolume->SetMaxValue(1.f);
		SldVolume->SetValue(S ? S->MasterVolume : 1.f);
		SldVolume->OnValueChanged.RemoveAll(this);
		SldVolume->OnValueChanged.AddDynamic(this, &UAyOptionsWidget::OnVolumeChanged);
	}
	if (ChkHeadBob)
	{
		ChkHeadBob->SetIsChecked(S ? S->bHeadBob : true);
		ChkHeadBob->OnCheckStateChanged.RemoveAll(this);
		ChkHeadBob->OnCheckStateChanged.AddDynamic(this, &UAyOptionsWidget::OnHeadBobChanged);
	}
	if (CmbQuality)
	{
		if (CmbQuality->GetOptionCount() == 0)
		{
			for (const TCHAR* Opt : { TEXT("Bas"), TEXT("Moyen"), TEXT("Élevé"), TEXT("Épique") }) { CmbQuality->AddOption(Opt); }
		}
		const int32 Level = S ? FMath::Clamp(S->GetOverallScalabilityLevel(), 0, 3) : 3;
		CmbQuality->SetSelectedIndex(Level < 0 ? 3 : Level);
		CmbQuality->OnSelectionChanged.RemoveAll(this);
		CmbQuality->OnSelectionChanged.AddDynamic(this, &UAyOptionsWidget::OnQualityChanged);
	}
	RefreshLabels();
}

void UAyOptionsWidget::RefreshLabels()
{
	if (!WidgetTree) return;
	UAyUserSettings* S = UAyUserSettings::GetAySettings();
	if (!S) return;
	if (UTextBlock* T = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Val_Sensibilite")))) { T->SetText(FText::FromString(FString::Printf(TEXT("%.1f"), S->MouseSensitivity))); }
	if (UTextBlock* T = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Val_FOV")))) { T->SetText(FText::FromString(FString::Printf(TEXT("%d°"), FMath::RoundToInt(S->FieldOfView)))); }
	if (UTextBlock* T = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Val_Volume")))) { T->SetText(FText::FromString(FString::Printf(TEXT("%d %%"), FMath::RoundToInt(S->MasterVolume * 100.f)))); }
}

void UAyOptionsWidget::OnSensitivityChanged(float Value)
{
	if (UAyUserSettings* S = UAyUserSettings::GetAySettings()) { S->MouseSensitivity = Value; S->ApplyAySettings(this); }
	RefreshLabels();
}

void UAyOptionsWidget::OnFOVChanged(float Value)
{
	if (UAyUserSettings* S = UAyUserSettings::GetAySettings()) { S->FieldOfView = FMath::RoundToFloat(Value); S->ApplyAySettings(this); }
	RefreshLabels();
}

void UAyOptionsWidget::OnVolumeChanged(float Value)
{
	if (UAyUserSettings* S = UAyUserSettings::GetAySettings()) { S->MasterVolume = Value; S->ApplyAySettings(this); }
	RefreshLabels();
}

void UAyOptionsWidget::OnHeadBobChanged(bool bChecked)
{
	if (UAyUserSettings* S = UAyUserSettings::GetAySettings()) { S->bHeadBob = bChecked; S->ApplyAySettings(this); }
}

void UAyOptionsWidget::OnQualityChanged(FString Item, ESelectInfo::Type SelectionType)
{
	UAyUserSettings* S = UAyUserSettings::GetAySettings();
	if (!S || !CmbQuality) return;
	const int32 Index = CmbQuality->GetSelectedIndex();
	if (Index >= 0)
	{
		S->SetOverallScalabilityLevel(Index);
		S->ApplySettings(false);
	}
}

void UAyOptionsWidget::OnMenuButton(FName ButtonName)
{
	if (ButtonName == TEXT("Btn_Retour")) { CloseOptions(); }
}

void UAyOptionsWidget::CloseOptions()
{
	if (UAyUserSettings* S = UAyUserSettings::GetAySettings())
	{
		S->ApplySettings(false);
		S->SaveSettings();
	}
	UAyMenuWidget* Parent = ParentMenu.Get();
	FadeOutThen([this, Parent]()
	{
		RemoveFromParent();
		if (Parent)
		{
			Parent->SetVisibility(ESlateVisibility::Visible);
			Parent->FadeIn();
			Parent->FocusFirstButton();
		}
	});
}

void UAyMainMenuWidget::OpenOptions()
{
	if (!OptionsWidgetClass) { return; }
	OptionsWidget = CreateWidget<UAyOptionsWidget>(GetOwningPlayer(), OptionsWidgetClass);
	if (!OptionsWidget) { return; }
	OptionsWidget->ParentMenu = this;
	OptionsWidget->AddToViewport(GetOwningPlayer() ? 50 : 50);
	SetVisibility(ESlateVisibility::Hidden);
}

void UAyTitleScreenWidget::NativeConstruct()
{
	if (ButtonNames.Num() == 0) { ButtonNames = { TEXT("Btn_Jouer"), TEXT("Btn_Options"), TEXT("Btn_Quitter") }; }
	Super::NativeConstruct();
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	FocusFirstButton();
}

void UAyTitleScreenWidget::OnMenuButton(FName ButtonName)
{
	if (ButtonName == TEXT("Btn_Jouer"))
	{
		const FName Level = WorldLevelName;
		FadeOutThen([this, Level]() { UGameplayStatics::OpenLevel(this, Level); });
	}
	else if (ButtonName == TEXT("Btn_Options"))
	{
		OpenOptions();
	}
	else if (ButtonName == TEXT("Btn_Quitter"))
	{
		FadeOutThen([this]() { UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false); });
	}
}

void UAyWelcomeWidget::NativeConstruct()
{
	if (ButtonNames.Num() == 0) { ButtonNames = { TEXT("Btn_Jouer"), TEXT("Btn_Options"), TEXT("Btn_Quitter") }; }
	Super::NativeConstruct();
	ShowImmediately();
	if (Player && Trailer)
	{
		Player->SetLooping(true);
		Player->PlayOnOpen = true;
		Player->OpenSource(Trailer);
	}
	if (Music && !MusicComponent)
	{
		MusicComponent = UGameplayStatics::CreateSound2D(this, Music, MusicVolume, 1.f, 0.f, nullptr, false, false);
		if (MusicComponent)
		{
			MusicComponent->bIsUISound = true;
			MusicComponent->FadeIn(2.f, MusicVolume);
		}
	}
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	FocusFirstButton();
}

void UAyWelcomeWidget::NativeDestruct()
{
	if (Player) { Player->Close(); }
	if (MusicComponent) { MusicComponent->Stop(); MusicComponent = nullptr; }
	Super::NativeDestruct();
}

void UAyWelcomeWidget::OnMenuButton(FName ButtonName)
{
	if (ButtonName == TEXT("Btn_Jouer"))
	{
		AAyWorldPlayerController* PC = Cast<AAyWorldPlayerController>(GetOwningPlayer());
		if (PC) { PC->StartFromWelcome(); }
		if (MusicComponent) { MusicComponent->FadeOut(PlayFadeDuration, 0.f); }
		SetVisibility(ESlateVisibility::HitTestInvisible);
		FadeDuration = PlayFadeDuration;
		FadeOutThen([this, PC]() { if (PC) { PC->CloseWelcome(); } else { RemoveFromParent(); } });
	}
	else if (ButtonName == TEXT("Btn_Options"))
	{
		OpenOptions();
	}
	else if (ButtonName == TEXT("Btn_Quitter"))
	{
		FadeOutThen([this]() { UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false); });
	}
}

void UAyPauseMenuWidget::NativeConstruct()
{
	if (ButtonNames.Num() == 0) { ButtonNames = { TEXT("Btn_Reprendre"), TEXT("Btn_Options"), TEXT("Btn_Titre") }; }
	if (WidgetTree && WidgetTree->FindWidget(TEXT("Btn_Reset")) && !ButtonNames.Contains(FName(TEXT("Btn_Reset"))))
	{
		ButtonNames.Add(TEXT("Btn_Reset"));
	}
	Super::NativeConstruct();
	Blur = WidgetTree ? Cast<UBackgroundBlur>(WidgetTree->FindWidget(TEXT("Blur"))) : nullptr;
	if (!Blur && WidgetTree)
	{
		WidgetTree->ForEachWidget([this](UWidget* W) { if (!Blur) { Blur = Cast<UBackgroundBlur>(W); } });
	}
	BlurTime = 0.f;
	if (Blur) { Blur->SetBlurStrength(0.f); }
	if (UWidget* Hint = WidgetTree ? WidgetTree->FindWidget(TEXT("Txt_Aide")) : nullptr) { Hint->SetVisibility(ESlateVisibility::Collapsed); }
}

void UAyPauseMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (Blur && BlurDuration > 0.f && BlurTime < BlurDuration)
	{
		BlurTime = FMath::Min(BlurTime + InDeltaTime, BlurDuration);
		Blur->SetBlurStrength(BlurStrength * (BlurTime / BlurDuration));
	}
}

void UAyPauseMenuWidget::Resume()
{
	FadeOutThen([this]()
	{
		if (AAyWorldPlayerController* PC = Cast<AAyWorldPlayerController>(GetOwningPlayer()))
		{
			PC->ClosePauseMenu();
		}
		else
		{
			RemoveFromParent();
		}
	});
}

void UAyPauseMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	AddResetButton();
}

void UAyPauseMenuWidget::AddResetButton()
{
	if (!WidgetTree || WidgetTree->FindWidget(TEXT("Btn_Reset")))
	{
		return;
	}
	UButton* Ref = Cast<UButton>(WidgetTree->FindWidget(TEXT("Btn_Titre")));
	UTextBlock* RefText = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Txt_Titre")));
	UWidget* RefBar = WidgetTree->FindWidget(TEXT("Bar_Titre"));
	UPanelWidget* Parent = Ref ? Ref->GetParent() : nullptr;
	if (!Ref || !RefText || !Parent)
	{
		return;
	}
	UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_Reset"));
	Btn->SetStyle(Ref->GetStyle());
	UOverlay* Content = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	ResetText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Reset"));
	ResetText->SetFont(RefText->GetFont());
	ResetText->SetColorAndOpacity(RefText->GetColorAndOpacity());
	ResetText->SetText(NSLOCTEXT("AyWorld", "ResetWorld", "RÉINITIALISER"));
	if (UOverlaySlot* S = Content->AddChildToOverlay(ResetText)) { S->SetHorizontalAlignment(HAlign_Left); S->SetVerticalAlignment(VAlign_Center); S->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f)); }
	if (RefBar)
	{
		if (UWidget* Bar = DuplicateObject<UWidget>(RefBar, WidgetTree, TEXT("Bar_Reset")))
		{
			if (UOverlaySlot* S = Content->AddChildToOverlay(Bar)) { S->SetHorizontalAlignment(HAlign_Left); S->SetVerticalAlignment(VAlign_Bottom); }
		}
	}
	Btn->AddChild(Content);
	UPanelSlot* NewSlot = Parent->InsertChildAt(Parent->GetChildIndex(Ref) + 1, Btn);
	if (UVerticalBoxSlot* RefSlot = Cast<UVerticalBoxSlot>(Ref->Slot))
	{
		if (UVerticalBoxSlot* VS = Cast<UVerticalBoxSlot>(NewSlot))
		{
			VS->SetPadding(RefSlot->GetPadding());
			VS->SetHorizontalAlignment(RefSlot->GetHorizontalAlignment());
			VS->SetVerticalAlignment(RefSlot->GetVerticalAlignment());
			VS->SetSize(RefSlot->GetSize());
		}
	}
}

void UAyPauseMenuWidget::OnMenuButton(FName ButtonName)
{
	if (ButtonName == TEXT("Btn_Reprendre"))
	{
		Resume();
	}
	else if (ButtonName == TEXT("Btn_Options"))
	{
		OpenOptions();
	}
	else if (ButtonName == TEXT("Btn_Reset"))
	{
		const float Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
		if (Now - ResetArmedAt > 5.f)
		{
			ResetArmedAt = Now;
			if (ResetText) { ResetText->SetText(NSLOCTEXT("AyWorld", "ResetConfirm", "EFFACER TOUT ?")); }
			return;
		}
		FadeOutThen([this]()
		{
			if (AAyWorldPlayerController* PC = Cast<AAyWorldPlayerController>(GetOwningPlayer())) { PC->ResetWorld(); }
		});
	}
	else if (ButtonName == TEXT("Btn_Titre"))
	{
		AAyWorldPlayerController* AyPC = Cast<AAyWorldPlayerController>(GetOwningPlayer());
		if (AyPC && AyPC->WelcomeWidgetClass)
		{
			FadeOutThen([AyPC]() { AyPC->ClosePauseMenu(); AyPC->OpenWelcome(); });
			return;
		}
		const FName Level = TitleLevelName;
		FadeOutThen([this, Level]()
		{
			if (APlayerController* PC = GetOwningPlayer()) { PC->SetPause(false); }
			UGameplayStatics::OpenLevel(this, Level);
		});
	}
}
