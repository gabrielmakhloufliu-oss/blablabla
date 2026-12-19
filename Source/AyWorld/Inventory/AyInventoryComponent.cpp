#include "Inventory/AyInventoryComponent.h"

#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "AyWorld.h"
#include "Build/AyCraftTypes.h"

const FName UAyInventoryComponent::AxeId(TEXT("Axe"));
const FName UAyInventoryComponent::WoodId(TEXT("Wood"));
const FName UAyInventoryComponent::KnifeId(TEXT("Knife"));
const FName UAyInventoryComponent::MeatId(TEXT("Meat"));

UAyInventoryComponent::UAyInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	AddMissingDefs();
}

void UAyInventoryComponent::AddMissingDefs()
{
	auto Add = [this](FName Id, const FText& Name, const TCHAR* Icon, int32 MaxStack)
	{
		if (!FindDef(Id))
		{
			FAyItemDef Def;
			Def.Id = Id;
			Def.DisplayName = Name;
			Def.Icon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(Icon));
			Def.MaxStack = MaxStack;
			ItemDefs.Add(Def);
		}
	};
	Add(AxeId, NSLOCTEXT("AyWorld", "ItemAxe", "Hache"), TEXT("/Game/UI/Textures/T_UI_Item_Axe.T_UI_Item_Axe"), 1);
	Add(WoodId, NSLOCTEXT("AyWorld", "ItemWood", "Bois"), TEXT("/Game/UI/Textures/T_UI_Item_Wood.T_UI_Item_Wood"), 99);
	Add(KnifeId, NSLOCTEXT("AyWorld", "ItemKnife", "Couteau de chasse"), TEXT("/Game/UI/Textures/T_UI_Item_Knife.T_UI_Item_Knife"), 1);
	Add(MeatId, NSLOCTEXT("AyWorld", "ItemMeat", "Viande"), TEXT("/Game/UI/Textures/T_UI_Item_Meat.T_UI_Item_Meat"), 20);
	Add(TEXT("Quartz"), NSLOCTEXT("AyWorld", "ItemQuartz", "Quartz"), TEXT("/Game/UI/Textures/T_UI_Item_Quartz.T_UI_Item_Quartz"), 40);
	Add(TEXT("Flint"), NSLOCTEXT("AyWorld", "ItemFlint", "Silex"), TEXT("/Game/UI/Textures/T_UI_Item_Flint.T_UI_Item_Flint"), 40);
	Add(TEXT("Mushroom"), NSLOCTEXT("AyWorld", "ItemMushroom", "Cèpes"), TEXT("/Game/UI/Textures/T_UI_Item_Mushroom.T_UI_Item_Mushroom"), 30);
	Add(TEXT("Berries"), NSLOCTEXT("AyWorld", "ItemBerries", "Airelles"), TEXT("/Game/UI/Textures/T_UI_Item_Berries.T_UI_Item_Berries"), 60);
	Add(TEXT("Arnica"), NSLOCTEXT("AyWorld", "ItemArnica", "Arnica"), TEXT("/Game/UI/Textures/T_UI_Item_Arnica.T_UI_Item_Arnica"), 30);
	auto AddCraft = [&Add](FName Id, const FText& Name, int32 MaxStack)
	{
		const FString Path = FString::Printf(TEXT("/Game/UI/Textures/T_UI_Item_%s.T_UI_Item_%s"), *Id.ToString(), *Id.ToString());
		Add(Id, Name, *Path, MaxStack);
	};
	AddCraft(AyItems::Pickaxe, NSLOCTEXT("AyWorld", "ItemPickaxe", "Pioche"), 1);
	AddCraft(AyItems::Shovel, NSLOCTEXT("AyWorld", "ItemShovel", "Pelle"), 1);
	AddCraft(AyItems::Rake, NSLOCTEXT("AyWorld", "ItemRake", "Râteau"), 1);
	AddCraft(AyItems::Bucket, NSLOCTEXT("AyWorld", "ItemBucket", "Seau"), 1);
	AddCraft(AyItems::BucketWater, NSLOCTEXT("AyWorld", "ItemBucketWater", "Seau d'eau"), 1);
	AddCraft(AyItems::Saw, NSLOCTEXT("AyWorld", "ItemSaw", "Scie"), 1);
	AddCraft(AyItems::Chisel, NSLOCTEXT("AyWorld", "ItemChisel", "Ciseau et massette"), 1);
	AddCraft(AyItems::Hammer, NSLOCTEXT("AyWorld", "ItemHammer", "Marteau"), 1);
	AddCraft(AyItems::Soil, NSLOCTEXT("AyWorld", "ItemSoil", "Terre"), 99);
	AddCraft(AyItems::Sand, NSLOCTEXT("AyWorld", "ItemSand", "Sable"), 99);
	AddCraft(AyItems::Gravel, NSLOCTEXT("AyWorld", "ItemGravel", "Gravier"), 99);
	AddCraft(AyItems::Clay, NSLOCTEXT("AyWorld", "ItemClay", "Argile"), 99);
	AddCraft(AyItems::Snow, NSLOCTEXT("AyWorld", "ItemSnow", "Neige"), 99);
	AddCraft(AyItems::Stone, NSLOCTEXT("AyWorld", "ItemStone", "Pierre"), 99);
	AddCraft(AyItems::Bark, NSLOCTEXT("AyWorld", "ItemBark", "Écorce"), 99);
	AddCraft(AyItems::Plank, NSLOCTEXT("AyWorld", "ItemPlank", "Planche"), 99);
	AddCraft(AyItems::Beam, NSLOCTEXT("AyWorld", "ItemBeam", "Poutre"), 99);
	AddCraft(AyItems::StoneBrick, NSLOCTEXT("AyWorld", "ItemStoneBrick", "Pierre de taille"), 99);
	AddCraft(AyItems::Adobe, NSLOCTEXT("AyWorld", "ItemAdobe", "Brique d'adobe"), 99);
	AddCraft(AyItems::Shingles, NSLOCTEXT("AyWorld", "ItemShingles", "Panneau de bardeaux"), 99);
	AddCraft(AyItems::Handle, NSLOCTEXT("AyWorld", "ItemHandle", "Manche"), 99);
	AddCraft(AyItems::Rope, NSLOCTEXT("AyWorld", "ItemRope", "Corde"), 99);
	AddCraft(AyItems::Door, NSLOCTEXT("AyWorld", "ItemDoor", "Porte"), 10);
	AddCraft(AyItems::Window, NSLOCTEXT("AyWorld", "ItemWindow", "Fenêtre à volets"), 10);
	AddCraft(AyItems::Manual, NSLOCTEXT("AyWorld", "ItemManual", "Manuel du bâtisseur"), 1);
	AddCraft(AyItems::HouseKit, NSLOCTEXT("AyWorld", "ItemHouseKit", "Maison en kit"), 5);
	AddCraft(AyItems::Compass, NSLOCTEXT("AyWorld", "ItemCompass", "Boussole des cataclysmes"), 1);
}

void UAyInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	AddMissingDefs();
	Slots.SetNum(SlotCount);
}

float UAyInventoryComponent::Now() const
{
	const UWorld* W = GetWorld();
	return W ? W->GetTimeSeconds() : 0.f;
}

void UAyInventoryComponent::MarkChanged()
{
	LastChangeTime = Now();
}

const FAyItemDef* UAyInventoryComponent::FindDef(FName ItemId) const
{
	return ItemDefs.FindByPredicate([ItemId](const FAyItemDef& D) { return D.Id == ItemId; });
}

int32 UAyInventoryComponent::AddItem(FName ItemId, int32 Count)
{
	const FAyItemDef* Def = FindDef(ItemId);
	if (!Def || Count <= 0)
	{
		return 0;
	}
	if (Slots.Num() != SlotCount)
	{
		Slots.SetNum(SlotCount);
	}
	int32 Left = Count;
	for (FAyItemStack& S : Slots)
	{
		if (Left > 0 && S.ItemId == ItemId && S.Count < Def->MaxStack)
		{
			const int32 N = FMath::Min(Left, Def->MaxStack - S.Count);
			S.Count += N;
			Left -= N;
		}
	}
	for (FAyItemStack& S : Slots)
	{
		if (Left > 0 && S.IsEmpty())
		{
			const int32 N = FMath::Min(Left, Def->MaxStack);
			S.ItemId = ItemId;
			S.Count = N;
			Left -= N;
		}
	}
	const int32 Added = Count - Left;
	if (Added > 0)
	{
		LastGainItem = ItemId;
		LastGainCount = Added;
		LastGainTime = Now();
		MarkChanged();
	}
	if (Left > 0)
	{
		UE_LOG(LogAyWorld, Log, TEXT("Inventaire plein : %d %s perdus"), Left, *ItemId.ToString());
	}
	return Added;
}

int32 UAyInventoryComponent::RemoveItem(FName ItemId, int32 Count)
{
	int32 Left = Count;
	for (int32 i = Slots.Num() - 1; i >= 0 && Left > 0; --i)
	{
		FAyItemStack& S = Slots[i];
		if (S.ItemId == ItemId)
		{
			const int32 N = FMath::Min(Left, S.Count);
			S.Count -= N;
			Left -= N;
			if (S.Count <= 0)
			{
				S = FAyItemStack();
			}
		}
	}
	if (Left != Count)
	{
		MarkChanged();
	}
	return Count - Left;
}

int32 UAyInventoryComponent::CountItem(FName ItemId) const
{
	int32 N = 0;
	for (const FAyItemStack& S : Slots)
	{
		N += S.ItemId == ItemId ? S.Count : 0;
	}
	return N;
}

int32 UAyInventoryComponent::FindSlot(FName ItemId) const
{
	return Slots.IndexOfByPredicate([ItemId](const FAyItemStack& S) { return S.ItemId == ItemId && S.Count > 0; });
}

bool UAyInventoryComponent::IsEmpty() const
{
	return !Slots.ContainsByPredicate([](const FAyItemStack& S) { return !S.IsEmpty(); });
}

FName UAyInventoryComponent::GetActiveItem() const
{
	return Slots.IsValidIndex(ActiveSlot) && !Slots[ActiveSlot].IsEmpty() ? Slots[ActiveSlot].ItemId : NAME_None;
}

void UAyInventoryComponent::ReplaceInSlot(int32 Slot, FName ItemId, int32 Count)
{
	if (!Slots.IsValidIndex(Slot))
	{
		return;
	}
	Slots[Slot].ItemId = Count > 0 ? ItemId : NAME_None;
	Slots[Slot].Count = FMath::Max(Count, 0);
	MarkChanged();
}

void UAyInventoryComponent::SetSlots(const TArray<FAyItemStack>& InSlots, int32 InActiveSlot)
{
	Slots.SetNum(SlotCount);
	for (int32 i = 0; i < SlotCount; ++i)
	{
		Slots[i] = InSlots.IsValidIndex(i) && FindDef(InSlots[i].ItemId) ? InSlots[i] : FAyItemStack();
	}
	ActiveSlot = FMath::Clamp(InActiveSlot, 0, FMath::Min(HotbarSize, SlotCount) - 1);
	MarkChanged();
	OnActiveSlotChanged.Broadcast(ActiveSlot);
}

void UAyInventoryComponent::MoveSlot(int32 From, int32 To)
{
	if (!Slots.IsValidIndex(From) || !Slots.IsValidIndex(To) || From == To || Slots[From].IsEmpty())
	{
		return;
	}
	FAyItemStack& A = Slots[From];
	FAyItemStack& B = Slots[To];
	const FAyItemDef* Def = FindDef(A.ItemId);
	if (B.ItemId == A.ItemId && Def)
	{
		const int32 N = FMath::Min(A.Count, Def->MaxStack - B.Count);
		B.Count += N;
		A.Count -= N;
		if (A.Count <= 0) { A = FAyItemStack(); }
	}
	else
	{
		Swap(A, B);
	}
	MarkChanged();
	OnActiveSlotChanged.Broadcast(ActiveSlot);
}

int32 UAyInventoryComponent::RoomFor(FName ItemId) const
{
	const FAyItemDef* Def = FindDef(ItemId);
	if (!Def)
	{
		return 0;
	}
	int32 Room = 0;
	for (const FAyItemStack& S : Slots)
	{
		Room += S.IsEmpty() ? Def->MaxStack : (S.ItemId == ItemId ? Def->MaxStack - S.Count : 0);
	}
	return Room;
}

void UAyInventoryComponent::SetActiveSlot(int32 Slot)
{
	if (Slot == ActiveSlot || Slot < 0 || Slot >= FMath::Min(HotbarSize, SlotCount))
	{
		return;
	}
	ActiveSlot = Slot;
	LastSelectTime = Now();
	MarkChanged();
	OnActiveSlotChanged.Broadcast(ActiveSlot);
}

void UAyInventoryComponent::CycleActiveSlot(int32 Direction)
{
	const int32 N = FMath::Min(HotbarSize, SlotCount);
	if (N > 0 && Direction != 0)
	{
		SetActiveSlot(((ActiveSlot + Direction) % N + N) % N);
	}
}
