#pragma once

#include "CoreMinimal.h"
#include "UI/AyMenuWidget.h"
#include "AyDialogueWidget.generated.h"

class UTextBlock;
class UWidget;

DECLARE_MULTICAST_DELEGATE_OneParam(FAyDialogueChoiceEvent, int32);
DECLARE_MULTICAST_DELEGATE(FAyDialogueAdvanceEvent);

UCLASS(Abstract)
class AYWORLD_API UAyDialogueWidget : public UAyMenuWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Dialogue")
	float RevealRate = 48.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Dialogue")
	FLinearColor SpeakerColor = FLinearColor(0.807f, 0.539f, 0.195f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Dialogue")
	FLinearColor PlayerColor = FLinearColor(0.247f, 0.663f, 0.647f, 1.f);

	void ShowLine(const FText& Speaker, const FText& Line, bool bPlayer);
	void ShowChoices(const TArray<FText>& Choices);
	void HideChoices();
	bool IsRevealing() const;
	void RevealAll();
	bool HasChoices() const { return NumChoices > 0; }

	FAyDialogueChoiceEvent OnChoice;
	FAyDialogueAdvanceEvent OnAdvance;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void OnMenuButton(FName ButtonName) override;
	virtual void OnBack() override;

private:
	UTextBlock* Text(FName Name) const;

	FString FullLine;
	float RevealTime = 0.f;
	int32 NumChoices = 0;
	float ChoicesShownAt = -1.f;
};
