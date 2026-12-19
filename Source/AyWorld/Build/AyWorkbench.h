#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Build/AyCraftTypes.h"
#include "AyWorkbench.generated.h"

class UStaticMeshComponent;
class UAyInventoryComponent;
class USoundBase;

namespace AyCraft
{
	AYWORLD_API TArray<FAyRecipe> DefaultRecipes();

	AYWORLD_API int32 MaxCrafts(const UAyInventoryComponent& Inv, const FAyRecipe& Recipe);

	AYWORLD_API int32 Craft(UAyInventoryComponent& Inv, const FAyRecipe& Recipe, int32 Times);
}

UCLASS()
class AYWORLD_API AAyWorkbench : public AActor
{
	GENERATED_BODY()

public:
	AAyWorkbench();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AyWorld|Craft")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TArray<FAyRecipe> Recipes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TObjectPtr<USoundBase> CraftSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	FText PromptText = NSLOCTEXT("AyWorld", "UseWorkbench", "Utiliser l'établi");

	const TArray<FAyRecipe>& GetRecipes();

protected:
	virtual void BeginPlay() override;
};
