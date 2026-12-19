#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Disaster/AyDisasterTypes.h"
#include "AyDisasterScreen.generated.h"

class UButton;
class UTextBlock;
class USlider;
class UFont;
class UAyDisasterScreen;

DECLARE_MULTICAST_DELEGATE(FAyDisasterScreenClose);

UCLASS()
class UAyDisasterClick : public UObject
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UAyDisasterScreen> Screen;
	int32 Action = 0;

	UFUNCTION()
	void Clicked();
};

UCLASS()
class AYWORLD_API UAyDisasterScreen : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup();
	void OnAction(int32 Action);

	FAyDisasterScreenClose OnCloseRequested;

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	UFUNCTION() void OnHourChanged(float Value);
	UButton* MakeButton(const FText& Title, const FText& Sub, int32 Action, float MinWidth, UTextBlock** OutTitle = nullptr);
	UTextBlock* MakeText(const FText& Text, UFont* InFont, float Size, const FLinearColor& Color);
	void RefreshState();
	void StyleButton(UButton* B, bool bSelected);

	UPROPERTY() TObjectPtr<UFont> Sans;
	UPROPERTY() TObjectPtr<UFont> Serif;
	UPROPERTY() TArray<TObjectPtr<UAyDisasterClick>> Clicks;
	UPROPERTY() TArray<TObjectPtr<UButton>> WeatherButtons;
	UPROPERTY() TObjectPtr<UButton> LaserButton;
	UPROPERTY() TObjectPtr<UTextBlock> LaserText;
	UPROPERTY() TObjectPtr<UTextBlock> HourText;
	UPROPERTY() TObjectPtr<USlider> HourSlider;
	UPROPERTY() TObjectPtr<UButton> FirstFocus;
	UPROPERTY() TObjectPtr<class USoundBase> ClickSound;
};
