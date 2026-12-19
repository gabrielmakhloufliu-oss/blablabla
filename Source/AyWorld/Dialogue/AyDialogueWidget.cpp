#include "Dialogue/AyDialogueWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"

void UAyDialogueWidget::NativeConstruct()
{
	ButtonNames = { TEXT("Btn_Choice0"), TEXT("Btn_Choice1"), TEXT("Btn_Choice2") };
	FadeDuration = 0.35f;
	Super::NativeConstruct();
	HideChoices();
}

UTextBlock* UAyDialogueWidget::Text(FName Name) const
{
	return WidgetTree ? Cast<UTextBlock>(WidgetTree->FindWidget(Name)) : nullptr;
}

void UAyDialogueWidget::ShowLine(const FText& Speaker, const FText& Line, bool bPlayer)
{
	if (UTextBlock* S = Text(TEXT("Txt_Speaker")))
	{
		S->SetText(FText::FromString(Speaker.ToString().ToUpper()));
		S->SetColorAndOpacity(FSlateColor(bPlayer ? PlayerColor : SpeakerColor));
	}
	FullLine = Line.ToString();
	RevealTime = 0.f;
	if (UTextBlock* L = Text(TEXT("Txt_Line")))
	{
		L->SetText(FText::GetEmpty());
	}
	HideChoices();
}

void UAyDialogueWidget::ShowChoices(const TArray<FText>& Choices)
{
	NumChoices = FMath::Min(Choices.Num(), 3);
	for (int32 i = 0; i < 3; ++i)
	{
		const FName Btn(*FString::Printf(TEXT("Btn_Choice%d"), i));
		if (UButton* B = FindButton(Btn))
		{
			B->SetVisibility(i < NumChoices ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		}
		if (UTextBlock* T = Text(FName(*FString::Printf(TEXT("Txt_Choice%d"), i))))
		{
			T->SetText(i < NumChoices ? Choices[i] : FText::GetEmpty());
		}
	}
	if (UWidget* Box = WidgetTree ? WidgetTree->FindWidget(TEXT("Box_Choices")) : nullptr)
	{
		Box->SetVisibility(NumChoices > 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	ChoicesShownAt = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
	FocusFirstButton();
}

void UAyDialogueWidget::HideChoices()
{
	NumChoices = 0;
	for (int32 i = 0; i < 3; ++i)
	{
		if (UButton* B = FindButton(FName(*FString::Printf(TEXT("Btn_Choice%d"), i))))
		{
			B->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (UWidget* Box = WidgetTree ? WidgetTree->FindWidget(TEXT("Box_Choices")) : nullptr)
	{
		Box->SetVisibility(ESlateVisibility::Collapsed);
	}
	SetKeyboardFocus();
}

bool UAyDialogueWidget::IsRevealing() const
{
	return RevealTime * RevealRate < FullLine.Len();
}

void UAyDialogueWidget::RevealAll()
{
	RevealTime = (FullLine.Len() + 1) / FMath::Max(RevealRate, 1.f);
	if (UTextBlock* L = Text(TEXT("Txt_Line")))
	{
		L->SetText(FText::FromString(FullLine));
	}
}

void UAyDialogueWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (IsRevealing())
	{
		RevealTime += InDeltaTime;
		const int32 Count = FMath::Min(FMath::FloorToInt(RevealTime * RevealRate), FullLine.Len());
		if (UTextBlock* L = Text(TEXT("Txt_Line")))
		{
			L->SetText(FText::FromString(FullLine.Left(Count)));
		}
	}
}

FReply UAyDialogueWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (NumChoices == 0 && (Key == EKeys::E || Key == EKeys::SpaceBar || Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom))
	{
		OnAdvance.Broadcast();
		return FReply::Handled();
	}
	if (NumChoices > 0)
	{
		static const FKey Numbers[3] = { EKeys::One, EKeys::Two, EKeys::Three };
		for (int32 i = 0; i < NumChoices; ++i)
		{
			if (Key == Numbers[i])
			{
				OnChoice.Broadcast(i);
				return FReply::Handled();
			}
		}
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UAyDialogueWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (NumChoices == 0)
	{
		OnAdvance.Broadcast();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UAyDialogueWidget::OnMenuButton(FName ButtonName)
{
	if (GetWorld() && GetWorld()->GetRealTimeSeconds() - ChoicesShownAt < 0.25f)
	{
		return;
	}
	const FString S = ButtonName.ToString();
	const int32 Index = FCString::Atoi(*S.Right(1));
	if (Index >= 0 && Index < NumChoices)
	{
		OnChoice.Broadcast(Index);
	}
}

void UAyDialogueWidget::OnBack()
{
	if (NumChoices == 0)
	{
		OnAdvance.Broadcast();
	}
}
