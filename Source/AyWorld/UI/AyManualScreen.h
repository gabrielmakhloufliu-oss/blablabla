#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AyManualScreen.generated.h"

class UImage;
class UTextBlock;
class UButton;
class UFont;
class UAyManualScreen;

DECLARE_MULTICAST_DELEGATE(FAyManualClose);

struct FAyManualPage
{
	FText Title;
	FText Body;
	FString Image;
	FText Caption;
};

UCLASS()
class UAyManualClick : public UObject
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UAyManualScreen> Screen;
	int32 Delta = 1;

	UFUNCTION()
	void Clicked();
};

UCLASS()
class AYWORLD_API UAyManualScreen : public UUserWidget
{
	GENERATED_BODY()

public:
	static TArray<FAyManualPage> Pages();

	void Setup();
	UFUNCTION(BlueprintCallable, Category="AyWorld|Manual")
	void Turn(int32 Delta);

	FAyManualClose OnCloseRequested;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Manual")
	TObjectPtr<class USoundBase> PageSound;

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void Show();
	UTextBlock* MakeText(const FText& Text, UFont* InFont, float Size, const FLinearColor& Color);

	UPROPERTY() TObjectPtr<UFont> Serif;
	UPROPERTY() TObjectPtr<UFont> SerifBold;
	UPROPERTY() TObjectPtr<UTextBlock> TitleText;
	UPROPERTY() TObjectPtr<UTextBlock> BodyText;
	UPROPERTY() TObjectPtr<UTextBlock> CaptionText;
	UPROPERTY() TObjectPtr<UTextBlock> FolioText;
	UPROPERTY() TObjectPtr<UImage> Picture;
	UPROPERTY() TObjectPtr<UButton> PrevButton;
	UPROPERTY() TObjectPtr<UButton> NextButton;
	UPROPERTY() TArray<TObjectPtr<UAyManualClick>> Clicks;

	TArray<FAyManualPage> Content;
	int32 Page = 0;
};
