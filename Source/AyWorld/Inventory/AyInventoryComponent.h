#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AyInventoryComponent.generated.h"

class UTexture2D;

USTRUCT(BlueprintType)
struct FAyItemDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Inventory")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Inventory")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Inventory")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Inventory", meta=(ClampMin="1"))
	int32 MaxStack = 99;
};

USTRUCT(BlueprintType)
struct FAyItemStack
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AyWorld|Inventory")
	FName ItemId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AyWorld|Inventory")
	int32 Count = 0;

	bool IsEmpty() const { return ItemId.IsNone() || Count <= 0; }
};

DECLARE_MULTICAST_DELEGATE_OneParam(FAyOnActiveSlotChanged, int32  );

UCLASS(ClassGroup=(AyWorld), meta=(BlueprintSpawnableComponent))
class AYWORLD_API UAyInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAyInventoryComponent();

	static const FName AxeId;
	static const FName WoodId;
	static const FName KnifeId;
	static const FName MeatId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AyWorld|Inventory", meta=(ClampMin="1", ClampMax="60"))
	int32 SlotCount = 40;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AyWorld|Inventory", meta=(ClampMin="1", ClampMax="12"))
	int32 HotbarSize = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Inventory")
	TArray<FAyItemDef> ItemDefs;

	UFUNCTION(BlueprintCallable, Category="AyWorld|Inventory")
	int32 AddItem(FName ItemId, int32 Count);

	UFUNCTION(BlueprintCallable, Category="AyWorld|Inventory")
	int32 RemoveItem(FName ItemId, int32 Count);

	UFUNCTION(BlueprintPure, Category="AyWorld|Inventory")
	int32 CountItem(FName ItemId) const;

	UFUNCTION(BlueprintPure, Category="AyWorld|Inventory")
	int32 FindSlot(FName ItemId) const;

	UFUNCTION(BlueprintCallable, Category="AyWorld|Inventory")
	void SetActiveSlot(int32 Slot);

	UFUNCTION(BlueprintCallable, Category="AyWorld|Inventory")
	void ReplaceInSlot(int32 Slot, FName ItemId, int32 Count);

	UFUNCTION(BlueprintCallable, Category="AyWorld|Inventory")
	void MoveSlot(int32 From, int32 To);

	void SetSlots(const TArray<FAyItemStack>& InSlots, int32 InActiveSlot);

	int32 RoomFor(FName ItemId) const;

	UFUNCTION(BlueprintCallable, Category="AyWorld|Inventory")
	void CycleActiveSlot(int32 Direction);

	UFUNCTION(BlueprintPure, Category="AyWorld|Inventory")
	int32 GetActiveSlot() const { return ActiveSlot; }

	UFUNCTION(BlueprintPure, Category="AyWorld|Inventory")
	FName GetActiveItem() const;

	const TArray<FAyItemStack>& GetSlots() const { return Slots; }
	bool IsEmpty() const;
	const FAyItemDef* FindDef(FName ItemId) const;

	float GetLastChangeTime() const { return LastChangeTime; }
	float GetLastSelectTime() const { return LastSelectTime; }
	FName GetLastGainItem() const { return LastGainItem; }
	int32 GetLastGainCount() const { return LastGainCount; }
	float GetLastGainTime() const { return LastGainTime; }

	FAyOnActiveSlotChanged OnActiveSlotChanged;

protected:
	virtual void BeginPlay() override;

private:
	void AddMissingDefs();
	float Now() const;
	void MarkChanged();

	UPROPERTY(VisibleAnywhere, Category="AyWorld|Inventory")
	TArray<FAyItemStack> Slots;

	int32 ActiveSlot = 0;
	float LastChangeTime = -1000.f;
	float LastSelectTime = -1000.f;
	FName LastGainItem;
	int32 LastGainCount = 0;
	float LastGainTime = -1000.f;
};
