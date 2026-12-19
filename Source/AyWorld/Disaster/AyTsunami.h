#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AyTsunami.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UAudioComponent;

UCLASS(NotBlueprintable, NotPlaceable)
class AYWORLD_API AAyTsunami : public AActor
{
	GENERATED_BODY()

public:
	AAyTsunami();

	static AAyTsunami* Spawn(UWorld* World, const FVector& Viewer, const FVector& ViewDir);

	UPROPERTY(EditAnywhere, Category="AyWorld|Tsunami") float Width = 600000.f;
	UPROPERTY(EditAnywhere, Category="AyWorld|Tsunami") float Depth = 16000.f;
	UPROPERTY(EditAnywhere, Category="AyWorld|Tsunami") float Crest = 9000.f;
	UPROPERTY(EditAnywhere, Category="AyWorld|Tsunami") float Speed = 4500.f;
	UPROPERTY(EditAnywhere, Category="AyWorld|Tsunami") float FloodRise = 3500.f;
	UPROPERTY(EditAnywhere, Category="AyWorld|Tsunami") float FloodDuration = 300.f;

	void Drain() { bDraining = true; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Sweep();
	void UpdatePlayer(float Dt);

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Wave;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Spray;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Flood;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WaveMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SprayMID;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Roar;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> FlowAudio;

	FVector Dir = FVector(-1.f, 0.f, 0.f);
	FVector Front = FVector::ZeroVector;
	FVector Origin = FVector::ZeroVector;
	float Level = 0.f;
	float Age = 0.f;
	float Grow = 0.f;
	float WaveFade = 1.f;
	float DrainOffset = 0.f;
	float SweepTimer = 0.f;
	float PassedAt = -1.f;
	bool bHitPlayer = false;
	bool bDraining = false;
	bool bSwimming = false;
};
