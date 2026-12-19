#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AyMeteor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UAudioComponent;

UCLASS(NotBlueprintable, NotPlaceable)
class AYWORLD_API AAyMeteor : public AActor
{
	GENERATED_BODY()

public:
	AAyMeteor();

	static AAyMeteor* Spawn(UWorld* World, const FVector& Target, const FVector& Viewer);

	UPROPERTY(EditAnywhere, Category="AyWorld|Meteor") float CraterRadius = 3000.f;
	UPROPERTY(EditAnywhere, Category="AyWorld|Meteor") float CraterDepth = 1400.f;
	UPROPERTY(EditAnywhere, Category="AyWorld|Meteor") float FlightTime = 4.2f;

	void Cool() { CoolRate = 1.f / 6.f; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void Impact();
	void TickCarve();
	UStaticMeshComponent* MakeMesh(UStaticMesh* Mesh, UMaterialInterface* Mat, TObjectPtr<UMaterialInstanceDynamic>* OutMID);
	void AddPuff(const FVector& At, float Size, float Life, float Rise, float Dark);

	struct FPuff { TObjectPtr<UStaticMeshComponent> Comp; TObjectPtr<UMaterialInstanceDynamic> MID; FVector Pos; float Size, Age, Life, Rise; };
	TArray<FPuff> Puffs;
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Keep;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Halo;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Trail;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Fireball;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FireballMID;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Shock;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ShockMID;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Lava;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LavaMID;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> LavaLight;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> LavaAudio;

	FVector Start = FVector::ZeroVector;
	FVector Target = FVector::ZeroVector;
	FVector Dir = FVector::ZeroVector;
	float GroundZ = 0.f;
	float Age = 0.f;
	float ImpactAge = -1.f;
	float PuffTimer = 0.f;
	float Heat = 1.f;
	float CoolRate = 1.f / 600.f;
	TArray<FBox2D> CarveTiles;
	int32 CarveSeed = 0;
};
