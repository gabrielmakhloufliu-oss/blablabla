#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AyAxePickup.generated.h"

class UStaticMeshComponent;
class USoundBase;
class AAyWorldCharacter;

UCLASS()
class AYWORLD_API AAyAxePickup : public AActor
{
	GENERATED_BODY()

public:
	AAyAxePickup();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Pickup")
	FText PromptText = NSLOCTEXT("AyWorld", "PickupAxe", "Ramasser la hache");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Pickup")
	TObjectPtr<USoundBase> PickupSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Pickup")
	FName ItemId = TEXT("Axe");

	UFUNCTION(BlueprintCallable, Category="AyWorld|Pickup")
	bool PickUp(AAyWorldCharacter* Character);

	UStaticMeshComponent* GetAxeMesh() const { return AxeMesh; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> BlockMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> AxeMesh;

	bool bTaken = false;
};
