#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Build/AyCraftTypes.h"
#include "AyTerrainChunk.generated.h"

class UDynamicMeshComponent;
class UMaterialInterface;
class UAyTerrainSubsystem;

UCLASS(NotBlueprintable, NotPlaceable)
class AYWORLD_API AAyTerrainChunk : public AActor
{
	GENERATED_BODY()

public:
	static constexpr int32 Cells = 64;
	static constexpr float Spacing = 12.5f;
	static constexpr float Size = Cells * Spacing;

	AAyTerrainChunk();

	bool Initialize(UAyTerrainSubsystem* InOwner, FIntPoint InCoord);

	FIntPoint Coord;

	TArray<float> H0;
	TArray<float> Cut;
	TArray<float> Loose;
	TArray<float> Water;
	TArray<float> Wet;
	TArray<uint8> Comp;
	TArray<uint8> Class;
	TArray<uint8> Noise;
	TArray<float> SkirtH0;
	float WaterTable = -UE_BIG_NUMBER;

	TArray<TWeakObjectPtr<UPrimitiveComponent>> LandscapeCollision;

	bool bMeshDirty = false;
	bool bCollisionDirty = false;
	bool bWaterDirty = false;
	bool bHasWater = false;
	float LastCollisionUpdate = -10.f;
	float LastVisualUpdate = -10.f;
	float LastEditTime = -100.f;

	static int32 Index(int32 X, int32 Y) { return Y * Cells + X; }
	FVector2D Origin() const { return FVector2D(Coord.X * Size, Coord.Y * Size); }

	void RebuildMeshes(bool bWithCollision);

	UDynamicMeshComponent* GetCollisionMesh() const { return CollisionMesh; }

protected:
	UPROPERTY(VisibleAnywhere, Category="Terrain")
	TObjectPtr<UDynamicMeshComponent> VisualMesh;

	UPROPERTY(VisibleAnywhere, Category="Terrain")
	TObjectPtr<UDynamicMeshComponent> CollisionMesh;

	UPROPERTY(VisibleAnywhere, Category="Terrain")
	TObjectPtr<UDynamicMeshComponent> WaterMesh;

private:
	TWeakObjectPtr<UAyTerrainSubsystem> Owner;
	bool bCollisionBuilt = false;
};
