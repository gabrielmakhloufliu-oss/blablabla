#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Inventory/AyInventoryComponent.h"
#include "AyCraftSave.generated.h"

USTRUCT()
struct FAyChunkSave
{
	GENERATED_BODY()

	UPROPERTY() FIntPoint Coord = FIntPoint::ZeroValue;
	UPROPERTY() TArray<float> Cut;
	UPROPERTY() TArray<float> Loose;
	UPROPERTY() TArray<float> Water;
	UPROPERTY() TArray<float> Wet;
	UPROPERTY() TArray<uint8> Comp;
};

USTRUCT()
struct FAyPieceSave
{
	GENERATED_BODY()

	UPROPERTY() FName Item;
	UPROPERTY() FTransform Transform;
};

UCLASS()
class AYWORLD_API UAyCraftSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static const FString SlotName;

	UPROPERTY() int32 Version = 1;
	UPROPERTY() TArray<FAyChunkSave> Chunks;
	UPROPERTY() TArray<FAyPieceSave> Pieces;
	UPROPERTY() TArray<FAyItemStack> Slots;
	UPROPERTY() int32 ActiveSlot = 0;
};
