#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AyLightning.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

UCLASS(NotBlueprintable, NotPlaceable)
class AYWORLD_API AAyLightning : public AActor
{
	GENERATED_BODY()

public:
	AAyLightning();

	static AAyLightning* Strike(UWorld* World, const FVector& Ground, bool bIgnite, float Scale);

	virtual void Tick(float DeltaSeconds) override;

private:
	void Build();
	void AddChannel(const TArray<FVector>& Points, float Radius);
	static void Subdivide(TArray<FVector>& Points, int32 Levels, float Rough);

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Segments;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> GroundLight;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> SkyLight;

	FVector Ground = FVector::ZeroVector;
	float Scale = 1.f;
	bool bIgnite = false;
	float Age = 0.f;
};
