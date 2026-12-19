#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AyFoliageLibrary.generated.h"

class USkeletalMesh;
class UStaticMesh;

UCLASS()
class AYWORLDEDITOR_API UAyFoliageLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Foliage")
	static int32 ApplyNaniteAssemblyFromSkeletalMesh(USkeletalMesh* Source, UStaticMesh* Target, const FString& SkeletalPartPrefix = TEXT("SKM_"));

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Foliage")
	static int32 GetNaniteAssemblyNodeCount(UStaticMesh* Mesh);

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Foliage")
	static int32 GetSkeletalNaniteAssemblyNodeCount(USkeletalMesh* Mesh);
};
