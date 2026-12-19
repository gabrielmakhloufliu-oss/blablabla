#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AyFoliageCell.generated.h"

class UHierarchicalInstancedStaticMeshComponent;

UCLASS()
class AYWORLD_API AAyFoliageCell : public AActor
{
	GENERATED_BODY()

public:
	AAyFoliageCell();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Foliage")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Instances;

	UFUNCTION(BlueprintCallable, Category="Foliage")
	void SetInstances(UStaticMesh* Mesh, const TArray<FTransform>& Transforms, int32 CullStart, int32 CullEnd, bool bCollision, bool bShadows);
};
