#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Build/AyCraftTypes.h"
#include "AyTerrainSubsystem.generated.h"

class AAyTerrainChunk;
class ALandscapeProxy;
class UTexture2D;
class UMaterialInterface;
class UMaterialParameterCollection;
class UInstancedStaticMeshComponent;
class UAyGroundProfile;
struct FAyChunkSave;

struct FAyGroundVolumes
{
	float Liters[(int32)EAyGround::Count] = {};

	float Total() const { float T = 0.f; for (float L : Liters) { T += L; } return T; }
	EAyGround Dominant() const
	{
		int32 Best = 0;
		for (int32 i = 1; i < (int32)EAyGround::Count; ++i) { if (Liters[i] > Liters[Best]) { Best = i; } }
		return (EAyGround)Best;
	}
};

UCLASS(BlueprintType)
class AYWORLD_API UAyGroundProfile : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ground")
	FVector2D Origin = FVector2D(-100800.0, -100800.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ground")
	float CellSize = 800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ground")
	int32 Resolution = 504;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ground")
	TArray<uint8> Classes;

	EAyGroundClass ClassAt(const FVector2D& XY) const;
};

UCLASS()
class AYWORLD_API UAyTerrainSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UAyTerrainSubsystem* Get(const UObject* WorldContext);

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual bool IsTickable() const override { return bStarted; }

	bool TraceTerrain(const FVector& Start, const FVector& End, FHitResult& OutHit, const AActor* Ignore) const;

	bool IsTerrainComponent(const UPrimitiveComponent* Component) const;

	FAyGroundVolumes Dig(const FVector& Point, const FVector& Direction, float Liters, float Radius, bool bCanDigRock, bool& bHitRock);

	void Deposit(EAyGround Ground, const FVector& Point, float Liters, float Radius);

	float Flatten(const FVector& Point, float Radius, float TargetZ, float MaxStep, EAyGround FillGround, float FillLiters, FAyGroundVolumes& Removed);

	void Sculpt(const FBox2D& Area, TFunctionRef<void(const FVector2D& XY, float& OutCut, float& OutRaise)> ShapeFn, EAyGround RaiseGround);

	int32 RepairDisasterDamage();

	void SetMaskFocus(const FVector2D& XY, float Seconds);

	void HideFoliageInBox(const FBox& Box);

	void AddWater(const FVector& Point, float Liters, float Radius = 40.f);

	float TakeWater(const FVector& Point, float Liters, float Radius = 60.f);

	float GetWaterDepth(const FVector& Point) const;

	EAyGround GetSurfaceGround(const FVector& Point) const;

	bool GetSurfaceHeight(const FVector2D& XY, float& OutZ) const;

	bool GetLandscapeHeight(const FVector2D& XY, float& OutZ) const;

	static EAyGround Strata(EAyGroundClass Class, float DepthCm, uint8 Noise, bool* bHumus = nullptr);

	int32 GetChunkCount() const { return Chunks.Num(); }

	void ExportChunks(TArray<FAyChunkSave>& Out) const;
	void ImportChunk(const FAyChunkSave& In);

	int32 GetChangeCounter() const { return ChangeCounter; }

	AAyTerrainChunk* FindChunk(FIntPoint Coord) const;
	bool FindVertex(int32 GX, int32 GY, AAyTerrainChunk*& OutChunk, int32& OutIndex) const;
	float VertexHeight(int32 GX, int32 GY) const;
	void VertexSurface(int32 GX, int32 GY, float OutW[(int32)EAyGround::Count], float& OutWet, float& OutHumus, bool& bOutActive) const;
	float VertexWater(int32 GX, int32 GY) const;
	float VertexLift(int32 GX, int32 GY) const;

	bool SampleLandscape(const FVector2D& XY, float& OutZ) const;

	UAyGroundProfile* GetProfile() const { return Profile; }

private:
	AAyTerrainChunk* EnsureChunk(FIntPoint Coord);
	void EnsureChunksAround(const FVector2D& Center, float Radius);
	void MarkDirty(const FVector2D& Center, float Radius, bool bSettle);
	void RefreshLandscapes();
	void UpdatePlayerCollision();
	void Settle(AAyTerrainChunk* Chunk, float& OutMoved);
	void FlowWater(AAyTerrainChunk* Chunk, float Dt, float& OutChanged);
	void HideFoliage(const FVector2D& Center, float Radius);
	void RefreshFoliageComponents();
	void UseClassicLandscape(const FVector2D& Center, float Radius);
	void UpdateMask(AAyTerrainChunk* Chunk);
	void RecenterMask(const FVector2D& Center);
	void UploadMask();
	bool IsCovered(const FVector2D& XY) const;
	float ReposeTan(const AAyTerrainChunk* Chunk, int32 Index) const;
	void AddLoose(AAyTerrainChunk* Chunk, int32 Index, float Amount, const float W[(int32)EAyGround::Count]);
	void LooseWeights(const AAyTerrainChunk* Chunk, int32 Index, float OutW[(int32)EAyGround::Count]) const;

	UPROPERTY(Transient)
	TMap<FIntPoint, TObjectPtr<AAyTerrainChunk>> Chunks;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ALandscapeProxy>> Landscapes;

	UPROPERTY(Transient)
	TObjectPtr<UAyGroundProfile> Profile;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MaskTexture;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> TerrainMPC;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> FoliageComponents;

	TSet<FIntPoint> Settling;
	TMap<FIntPoint, int32> QuietCount;
	TSet<FIntPoint> Watery;
	TSet<FIntPoint> PendingCollision;

	TArray<uint8> MaskData;
	FIntPoint MaskOriginTexel = FIntPoint::ZeroValue;
	FIntRect MaskDirty;
	bool bMaskDirty = false;

	TSet<TWeakObjectPtr<UPrimitiveComponent>> IgnoredLandscape;
	TSet<TWeakObjectPtr<ALandscapeProxy>> ClassicProxies;
	TSet<FIntPoint> DisasterChunks;
	FVector2D MaskFocus = FVector2D::ZeroVector;
	float MaskFocusUntil = -1.f;
	float SimAccum = 0.f;
	float FoliageRefreshTime = -100.f;
	float LastFoliageSweep = -100.f;
	bool bStarted = false;
	int32 ChangeCounter = 0;
};
