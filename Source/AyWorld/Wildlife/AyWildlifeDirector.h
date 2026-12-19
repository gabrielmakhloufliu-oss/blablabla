#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AyWildlifeDirector.generated.h"

class UAyCreatureSpecies;
class AAyCreature;

USTRUCT(BlueprintType)
struct FAyWildlifeGroup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wildlife")
	TObjectPtr<UAyCreatureSpecies> Species;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wildlife")
	FVector Center = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wildlife")
	float Radius = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wildlife")
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wildlife")
	TArray<FVector> Points;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wildlife")
	int32 Seed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wildlife")
	float Leash = 0.f;
};

USTRUCT(BlueprintType)
struct FAyWaterLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water")
	TArray<FVector> Points;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water")
	TArray<float> HalfWidths;
};

USTRUCT(BlueprintType)
struct FAyWaterArea
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water")
	TArray<FVector2D> Outline;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water")
	float SurfaceZ = 0.f;
};

struct FAyWaterInfo
{
	bool bInWater = false;
	float SurfaceZ = 0.f;
	FVector Downstream = FVector::ZeroVector;
	float EdgeDistance = 0.f;
	bool bLake = false;
};

UCLASS()
class AYWORLD_API AAyWildlifeDirector : public AActor
{
	GENERATED_BODY()

public:
	AAyWildlifeDirector();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wildlife")
	TArray<FAyWildlifeGroup> Groups;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water")
	TArray<FAyWaterLine> Rivers;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water")
	TArray<FAyWaterArea> Lakes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wildlife")
	float SpawnDistance = 45000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wildlife")
	float DormantDistance = 55000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wildlife")
	float RespawnDelay = 420.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wildlife")
	bool bEnabled = true;

	static AAyWildlifeDirector* Get(const UWorld* World);

	static bool LandscapeHeight(const UWorld* World, const FVector& At, float& OutZ, FVector* OutNormal = nullptr);

	static bool GroundHeight(const UWorld* World, const FVector& At, float& OutZ, FVector* OutNormal = nullptr, const AActor* Ignore = nullptr);

	const TArray<TWeakObjectPtr<AAyCreature>>& GetCreatures() const { return Creatures; }

	FAyWaterInfo QueryWater(const FVector& Location, float Margin = 0.f) const;

	void AlertGroup(AAyCreature* Source, bool bProvoked);

	void NotifyCreatureRemoved(AAyCreature* Creature);

	void DumpState() const;

	void SetEnabled(bool bEnable);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool TrySpawnGroup(int32 GroupIndex, const FVector& Viewer);
	AAyCreature* SpawnOne(int32 GroupIndex, const FVector& Home);
	bool FindGround(const FVector& Around, FVector& Out) const;

	TArray<TWeakObjectPtr<AAyCreature>> Creatures;
	TArray<bool> GroupSpawned;
	TArray<TPair<int32, float>> PendingRespawns;
	float ThinkTimer = 0.f;
};
