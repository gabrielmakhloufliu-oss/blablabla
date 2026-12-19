#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AyResourceField.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class USoundBase;

UCLASS()
class AYWORLD_API AAyResourceField : public AActor
{
	GENERATED_BODY()

public:
	AAyResourceField();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Resource")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Instances;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Resource")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Resource")
	FIntPoint CountRange = FIntPoint(1, 2);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Resource")
	FText Prompt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Resource")
	float RegrowTime = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Resource")
	TObjectPtr<USoundBase> PickSound;

	int32 Harvest(int32 Index, class AAyWorldCharacter* By);
	bool IsAvailable(int32 Index) const { return Index >= 0 && Index < Hidden.Num() ? !Hidden[Index] : Index >= 0; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	TArray<bool> Hidden;
	TArray<FTransform> Original;
	TArray<TPair<int32, float>> Regrow;
	float CheckTimer = 0.f;
};
