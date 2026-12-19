#include "UI/AyMenuWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Blueprint/WidgetTree.h"
#include "Styling/SlateTypes.h"
#include "Styling/SlateBrush.h"

void UAyMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	Entries.Reset();
	for (int32 i = 0; i < ButtonNames.Num() && i < 6; ++i)
	{
		FEntry E;
		E.Button = FindButton(ButtonNames[i]);
		const FString Suffix = ButtonNames[i].ToString().Replace(TEXT("Btn_"), TEXT(""));
		E.Bar = WidgetTree ? WidgetTree->FindWidget(FName(*FString::Printf(TEXT("Bar_%s"), *Suffix))) : nullptr;
		E.Text = Cast<UTextBlock>(WidgetTree ? WidgetTree->FindWidget(FName(*FString::Printf(TEXT("Txt_%s"), *Suffix))) : nullptr);
		if (E.Button.IsValid())
		{
			StyleButton(E.Button.Get());
			E.Button->OnClicked.RemoveAll(this);
			switch (i)
			{
			case 0: E.Button->OnClicked.AddDynamic(this, &UAyMenuWidget::OnButton0); break;
			case 1: E.Button->OnClicked.AddDynamic(this, &UAyMenuWidget::OnButton1); break;
			case 2: E.Button->OnClicked.AddDynamic(this, &UAyMenuWidget::OnButton2); break;
			case 3: E.Button->OnClicked.AddDynamic(this, &UAyMenuWidget::OnButton3); break;
			case 4: E.Button->OnClicked.AddDynamic(this, &UAyMenuWidget::OnButton4); break;
			default: E.Button->OnClicked.AddDynamic(this, &UAyMenuWidget::OnButton5); break;
			}
		}
		Entries.Add(E);
	}
	FadeAlpha = 0.f;
	FadeDirection = 1;
	SetRenderOpacity(0.f);
	FocusFirstButton();
}

void UAyMenuWidget::StyleButton(UButton* Button) const
{
	FButtonStyle Style = Button->GetStyle();
	FSlateBrush None;
	None.DrawAs = ESlateBrushDrawType::NoDrawType;
	Style.SetNormal(None).SetHovered(None).SetPressed(None).SetDisabled(None);
	Style.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
	Button->SetStyle(Style);
	Button->SetBackgroundColor(FLinearColor::Transparent);
}

void UAyMenuWidget::ShowImmediately()
{
	FadeAlpha = 1.f;
	FadeDirection = 0;
	SetRenderOpacity(1.f);
}

UButton* UAyMenuWidget::FindButton(FName Name) const
{
	return WidgetTree ? Cast<UButton>(WidgetTree->FindWidget(Name)) : nullptr;
}

void UAyMenuWidget::FocusFirstButton()
{
	for (const FEntry& E : Entries)
	{
		if (E.Button.IsValid())
		{
			E.Button->SetKeyboardFocus();
			return;
		}
	}
	SetKeyboardFocus();
}

void UAyMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (FadeDirection != 0 && FadeDuration > 0.f)
	{
		FadeAlpha = FMath::Clamp(FadeAlpha + FadeDirection * InDeltaTime / FadeDuration, 0.f, 1.f);
		const float Eased = 1.f - FMath::Square(1.f - FadeAlpha);
		SetRenderOpacity(Eased);
		if (FadeAlpha >= 1.f && FadeDirection > 0) { FadeDirection = 0; }
		if (FadeAlpha <= 0.f && FadeDirection < 0)
		{
			FadeDirection = 0;
			if (PendingAction && !bActionDone)
			{
				bActionDone = true;
				TFunction<void()> Action = MoveTemp(PendingAction);
				PendingAction = nullptr;
				Action();
			}
		}
	}
	bool bAnyFocused = false;
	for (const FEntry& E : Entries)
	{
		if (!E.Button.IsValid()) continue;
		const bool bHovered = E.Button->IsHovered();
		if (bHovered && !E.Button->HasKeyboardFocus())
		{
			E.Button->SetKeyboardFocus();
		}
		const bool bFocused = E.Button->HasKeyboardFocus() || bHovered;
		bAnyFocused |= bFocused;
		if (E.Bar.IsValid()) { E.Bar->SetVisibility(bFocused ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); }
		if (E.Text.IsValid()) { E.Text->SetRenderOpacity(bFocused ? 1.f : UnfocusedTextOpacity); }
	}
	if (!bAnyFocused && FadeDirection >= 0 && !HasFocusedDescendants() && !HasKeyboardFocus())
	{
		FocusFirstButton();
	}
}

FReply UAyMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		OnBack();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAyMenuWidget::HandleButton(int32 Index)
{
	if (FadeDirection < 0) return;
	if (ButtonNames.IsValidIndex(Index))
	{
		OnMenuButton(ButtonNames[Index]);
	}
}

void UAyMenuWidget::FadeOutThen(TFunction<void()> Action)
{
	PendingAction = MoveTemp(Action);
	bActionDone = false;
	FadeDirection = -1;
	if (FadeDuration <= 0.f) { FadeAlpha = 0.f; }
}

void UAyMenuWidget::FadeIn()
{
	FadeDirection = 1;
}
