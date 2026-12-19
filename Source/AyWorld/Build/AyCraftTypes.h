#pragma once

#include "CoreMinimal.h"
#include "AyCraftTypes.generated.h"

UENUM(BlueprintType)
enum class EAyGround : uint8
{
	Soil,
	Sand,
	Gravel,
	Clay,
	Snow,
	Rock,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EAyGroundClass : uint8
{
	Meadow,
	Dune,
	DryEarth,
	Taiga,
	Shore,
	Rocky,
	Count UMETA(Hidden)
};

namespace AyItems
{
	inline const FName Pickaxe(TEXT("Pickaxe"));
	inline const FName Shovel(TEXT("Shovel"));
	inline const FName Bucket(TEXT("Bucket"));
	inline const FName BucketWater(TEXT("BucketWater"));
	inline const FName Saw(TEXT("Saw"));
	inline const FName Chisel(TEXT("Chisel"));
	inline const FName Rake(TEXT("Rake"));
	inline const FName Hammer(TEXT("Hammer"));
	inline const FName Soil(TEXT("Soil"));
	inline const FName Sand(TEXT("Sand"));
	inline const FName Gravel(TEXT("Gravel"));
	inline const FName Clay(TEXT("Clay"));
	inline const FName Snow(TEXT("Snow"));
	inline const FName Wood(TEXT("Wood"));
	inline const FName Stone(TEXT("Stone"));
	inline const FName Bark(TEXT("Bark"));
	inline const FName Plank(TEXT("Plank"));
	inline const FName Beam(TEXT("Beam"));
	inline const FName StoneBrick(TEXT("StoneBrick"));
	inline const FName Adobe(TEXT("Adobe"));
	inline const FName Shingles(TEXT("Shingles"));
	inline const FName Handle(TEXT("Handle"));
	inline const FName Rope(TEXT("Rope"));
	inline const FName Door(TEXT("Door"));
	inline const FName Window(TEXT("Window"));
	inline const FName Flint(TEXT("Flint"));
	inline const FName Quartz(TEXT("Quartz"));
	inline const FName Manual(TEXT("Manual"));
	inline const FName HouseKit(TEXT("HouseKit"));
	inline const FName Compass(TEXT("Compass"));

	inline FName FromGround(EAyGround G)
	{
		switch (G)
		{
		case EAyGround::Sand:   return Sand;
		case EAyGround::Gravel: return Gravel;
		case EAyGround::Clay:   return Clay;
		case EAyGround::Snow:   return Snow;
		case EAyGround::Rock:   return Stone;
		default:                return Soil;
		}
	}

	inline bool ToGround(FName Item, EAyGround& Out)
	{
		if (Item == Soil) { Out = EAyGround::Soil; return true; }
		if (Item == Sand) { Out = EAyGround::Sand; return true; }
		if (Item == Gravel) { Out = EAyGround::Gravel; return true; }
		if (Item == Clay) { Out = EAyGround::Clay; return true; }
		if (Item == Snow) { Out = EAyGround::Snow; return true; }
		return false;
	}
}

USTRUCT(BlueprintType)
struct FAyIngredient
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	FName Item;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	int32 Count = 1;
};

USTRUCT(BlueprintType)
struct FAyRecipe
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	FName Output;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	int32 OutputCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TArray<FAyIngredient> Byproducts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TArray<FAyIngredient> Inputs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	FName Tool;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	FText Category;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	FText Description;
};
