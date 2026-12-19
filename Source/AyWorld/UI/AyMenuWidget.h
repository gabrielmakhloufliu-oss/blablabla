#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AyMenuWidget.generated.h"

class UButton;
class UTextBlock;
class UWidget;

UCLASS(Abstract)
class AYWORLD_API UAyMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Menu")
	TArray<FName> ButtonNames;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Menu")
	float FadeDuration = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Menu")
	float UnfocusedTextOpacity = 0.7f;

	void FadeOutThen(TFunction<void()> Action);

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Menu")
	void FadeIn();

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Menu")
	void FocusFirstButton();

	void ShowImmediately();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	virtual void OnMenuButton(FName ButtonName) {}
	virtual void OnBack() {}

	UButton* FindButton(FName Name) const;

private:
	UFUNCTION() void OnButton0() { HandleButton(0); }
	UFUNCTION() void OnButton1() { HandleButton(1); }
	UFUNCTION() void OnButton2() { HandleButton(2); }
	UFUNCTION() void OnButton3() { HandleButton(3); }
	UFUNCTION() void OnButton4() { HandleButton(4); }
	UFUNCTION() void OnButton5() { HandleButton(5); }
	void HandleButton(int32 Index);
	void StyleButton(UButton* Button) const;

	struct FEntry { TWeakObjectPtr<UButton> Button; TWeakObjectPtr<UWidget> Bar; TWeakObjectPtr<UTextBlock> Text; };
	TArray<FEntry> Entries;

	float FadeAlpha = 0.f;
	int32 FadeDirection = 1;
	TFunction<void()> PendingAction;
	bool bActionDone = false;
};
