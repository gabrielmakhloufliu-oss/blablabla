#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AyObstacleGrid.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class AYWORLD_API UAyObstacleGrid : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UAyObstacleGrid* Get(const UWorld* World);

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	bool SweepBlocked(const FVector& From, const FVector& To, float Radius, FVector* OutNormal = nullptr) const;

	void RemoveNear(const FVector& Location, float MaxDistance = 150.f);

	int32 Num() const { return Count; }

private:
	struct FTrunk
	{
		FVector2D P;
		float R;
	};

	void Scan();
	static FIntPoint Cell(const FVector2D& P) { return FIntPoint(FMath::FloorToInt(P.X / 800.f), FMath::FloorToInt(P.Y / 800.f)); }

	TMap<FIntPoint, TArray<FTrunk>> Grid;
	TSet<TWeakObjectPtr<UInstancedStaticMeshComponent>> Seen;
	float ScanTimer = 0.f;
	int32 Count = 0;
};
