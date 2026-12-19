#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Build/AyCraftTypes.h"
#include "AyCraftScreen.generated.h"

class UButton;
class UBorder;
class UImage;
class UTextBlock;
class UVerticalBox;
class UScrollBox;
class UFont;
class UAyInventoryComponent;
class AAyWorkbench;
class UAyCraftScreen;

DECLARE_MULTICAST_DELEGATE(FAyCraftScreenClose);

UCLASS()
class UAyCraftClick : public UObject
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UAyCraftScreen> Screen;
	int32 Kind = 0;
	int32 Index = 0;

	UFUNCTION()
	void Clicked();
};

UCLASS()
class AYWORLD_API UAyCraftScreen : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UAyInventoryComponent* InInventory, AAyWorkbench* InWorkbench);

	void OnClick(int32 Kind, int32 Index);

	FAyCraftScreenClose OnCloseRequested;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void Build();
	void RefreshSlots();
	void RefreshRecipes();
	void RefreshDetail();
	UButton* MakeButton(UWidget* Content, int32 Kind, int32 Index);
	UTextBlock* MakeText(const FText& Text, float Size, const FLinearColor& Color);
	UTexture2D* IconOf(FName Item) const;
	FText NameOf(FName Item) const;

	TWeakObjectPtr<UAyInventoryComponent> Inventory;
	TWeakObjectPtr<AAyWorkbench> Workbench;

	UPROPERTY()
	TArray<TObjectPtr<UAyCraftClick>> Clicks;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> SlotButtons;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> SlotFrames;

	UPROPERTY()
	TArray<TObjectPtr<UImage>> SlotIcons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> SlotCounts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> SlotNames;

	UPROPERTY()
	TObjectPtr<UVerticalBox> RecipePanel;

	UPROPERTY()
	TObjectPtr<UScrollBox> RecipeList;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> TabButtons;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> RecipeButtons;

	UPROPERTY()
	TObjectPtr<UTextBlock> DetailTitle;

	UPROPERTY()
	TObjectPtr<UTextBlock> DetailDesc;

	UPROPERTY()
	TObjectPtr<UVerticalBox> DetailIngredients;

	UPROPERTY()
	TObjectPtr<UButton> CraftButton;

	UPROPERTY()
	TObjectPtr<UButton> Craft5Button;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ItemNameText;

	UPROPERTY()
	TObjectPtr<UFont> Font;

	TArray<int32> VisibleRecipes;
	int32 Tab = 0;
	int32 SelectedRecipe = INDEX_NONE;
	int32 SelectedSlot = INDEX_NONE;
	float LastSeenChange = -1.f;
	float StatusUntil = 0.f;
};
