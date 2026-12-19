#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AyTornado.generated.h"

class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UAudioComponent;

UCLASS(NotBlueprintable, NotPlaceable)
class AYWORLD_API AAyTornado : public AActor
{
	GENERATED_BODY()

public:
	AAyTornado();

	static AAyTornado* Spawn(UWorld* World, const FVector& At);

	UPROPERTY(EditAnywhere, Category="AyWorld|Tornado") float Height = 90000.f;
	UPROPERTY(EditAnywhere, Category="AyWorld|Tornado") float TopRadius = 26000.f;
	UPROPERTY(EditAnywhere, Category="AyWorld|Tornado") float Speed = 1300.f;
	UPROPERTY(EditAnywhere, Category="AyWorld|Tornado") float SwirlSpeed = 5200.f;
	UPROPERTY(EditAnywhere, Category="AyWorld|Tornado") float CaptureRadius = 5500.f;

	FVector GetAxisAt(float H) const;
	float GetRadiusAt(float H) const;
	float GetSwirlSpeed() const { return SwirlSpeed * FMath::Max(Grow, 0.2f); }
	bool IsDissipating() const { return bDissipating; }
	void Dissipate() { bDissipating = true; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Steer(float Dt);
	void Capture();
	void UpdateVisuals(float Dt);
	void UpdatePlayer(float Dt);

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Shells;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> ShellMIDs;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Dust;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> DustOuter;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DustMID;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Debris;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Roar;

	struct FBit { float Angle, Radius, H, Climb, Spin, Size; FVector Shape; };
	TArray<FBit> Bits;

	FVector Heading = FVector(1.f, 0.f, 0.f);
	FVector WantHeading = FVector(1.f, 0.f, 0.f);
	FVector Velocity = FVector::ZeroVector;
	FVector Lean = FVector::ZeroVector;
	float Age = 0.f;
	float Grow = 0.f;
	float Fade = 1.f;
	float SteerTimer = 0.f;
	float CaptureTimer = 0.f;
	float PlantTimer = 0.f;
	float Water = 0.f;
	float WaterTarget = 0.f;
	float ClosestToPlayer = UE_BIG_NUMBER;
	bool bPassedPlayer = false;
	bool bDissipating = false;
	bool bPlayerCaught = false;
	bool bPlayerDone = false;
	float PlayerAngle = 0.f, PlayerH = 0.f, PlayerR = 0.f, PlayerRelease = 0.f;
};
