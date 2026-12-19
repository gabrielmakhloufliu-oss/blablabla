#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AyLandscapeLibrary.generated.h"

class UMaterial;
class UMaterialExpression;

class ALandscape;
class UMaterialInterface;

UCLASS()
class AYWORLDEDITOR_API UAyLandscapeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Landscape")
	static ALandscape* CreateLandscapeFromHeightmap(const FString& HeightmapFile, FVector Location, FVector Scale,
		int32 QuadsPerSection, int32 SectionsPerComponent, int32 ComponentCountX, int32 ComponentCountY,
		UMaterialInterface* Material, int32 WorldPartitionGridSize, bool bEnableNanite, bool bFlipYAxis);

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Landscape")
	static bool SetLandscapeNanite(ALandscape* Landscape, bool bEnable);

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Landscape")
	static FString GetMaterialDisplacementNode(UMaterial* Material);

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Landscape")
	static bool SetMaterialDisplacementNode(UMaterial* Material, UMaterialExpression* Expression);
};
