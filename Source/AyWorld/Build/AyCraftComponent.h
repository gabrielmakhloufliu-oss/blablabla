#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Build/AyCraftTypes.h"
#include "Build/AyBuildManager.h"
#include "Chop/AyAxeComponent.h"
#include "Chop/AyDebrisBurst.h"
#include "AyCraftComponent.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class USoundBase;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UInstancedStaticMeshComponent;
class AAyWorldCharacter;
class UAyTerrainSubsystem;

USTRUCT(BlueprintType)
struct FAyToolVisual
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tool")
	FName Item;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tool")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tool")
	FTransform MeshOffset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tool")
	FVector HoldLocation = FVector(38.f, 24.f, -30.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tool")
	FRotator HoldRotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tool")
	TArray<FAyAxeSwingKey> SwingKeys;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tool")
	TArray<FAyAxeSwingKey> RecoilKeys;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tool")
	float ImpactTime = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tool")
	TObjectPtr<USoundBase> SwingSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tool")
	bool bAimForearmAtElbow = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tool")
	FVector GripForearmDir = FVector(-1.f, 0.f, -0.1f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tool")
	FVector GripHandleDir = FVector(-0.33f, 0.f, 0.94f);
};

USTRUCT(BlueprintType)
struct FAyGroundFX
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	EAyGround Ground = EAyGround::Soil;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	FAyDebrisParams Chunks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	FAyDebrisParams Dust;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	FAyDebrisParams Stream;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	TObjectPtr<USoundBase> DigSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	TObjectPtr<USoundBase> PourSound;
};

USTRUCT(BlueprintType)
struct FAyBreakableRock
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rock")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rock")
	float HitsPerMeter = 6.f;
};

UCLASS(ClassGroup=(AyWorld), meta=(BlueprintSpawnableComponent))
class AYWORLD_API UAyCraftComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAyCraftComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TArray<FAyToolVisual> Tools;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TArray<FAyGroundFX> GroundFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TArray<FAyPieceDef> Pieces;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TArray<FAyBreakableRock> Rocks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TObjectPtr<UMaterialInterface> GhostMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	float ShovelLiters = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	float StoneLiters = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	float BucketLiters = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	float DigLiters = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	float DigRadius = 48.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	float PickLiters = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	float PickRadius = 34.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	int32 PourUnits = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	float PlaceInterval = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	float Reach = 330.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	float BuildReach = 520.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TObjectPtr<USoundBase> RockHitSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TObjectPtr<USoundBase> RockBreakSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TObjectPtr<USoundBase> WaterFillSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TObjectPtr<USoundBase> WaterPourSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TObjectPtr<USoundBase> SawSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TObjectPtr<USoundBase> ChiselSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	TObjectPtr<USoundBase> HammerSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	FAyDebrisParams RockChipsFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	FAyDebrisParams RockDustFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	FAyDebrisParams SawdustFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	FAyDebrisParams WaterFX;

	bool HandlesItem(FName Item) const;

	void SetActiveItem(FName Item, UAyAxeComponent* ToolView);

	void Primary();

	void RotatePiece();
	void TiltPiece();

	bool GetPrompt(FText& OutAction, FText& OutHint) const;

	bool TryInteract();

	bool IsBusy() const;

	bool SaveCraft();

	bool BuildHouseAt(const FVector& Center, float Yaw);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	float HouseBuildRate = 45.f;
	bool LoadCraft();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	float AutosaveInterval = 30.f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	enum class EKind : uint8 { None, Tool, Loose, Piece, House };

	AAyWorldCharacter* GetCharacter() const;
	UAyTerrainSubsystem* Terrain() const;
	AAyBuildManager* Manager();
	void Eye(FVector& OutLoc, FVector& OutDir) const;

	void HandleImpact();
	void DoDig(bool bPickaxe);
	void DoRake();
	void DoBucket();
	void DoPourLoose();
	void DoSaw();
	void DoChisel();
	void DoHammer();
	bool HitRockInstance(const FHitResult& Hit);
	bool FindRock(FHitResult& OutHit) const;

	void Grant(const struct FAyGroundVolumes& V, const FVector& Where);
	void PlayGroundFX(EAyGround G, const FVector& Point, const FVector& Normal, float Scale, bool bDig);
	const FAyGroundFX* FindFX(EAyGround G) const;

	void UpdateGhost();
	bool ComputePlacement(int32 Def, FTransform& Out) const;
	void PlacePiece();
	int32 TargetPiece(FHitResult* OutHit = nullptr) const;
	bool TraceView(float Dist, FHitResult& OutHit, bool& bTerrain) const;

	EKind Kind = EKind::None;
	FName Active;
	TWeakObjectPtr<UAyAxeComponent> View;

	float Bank[(int32)EAyGround::Count] = {};

	float RakeZ = 0.f;
	float LastRakeTime = -100.f;

	int32 WorkPiece = INDEX_NONE;
	int32 WorkStrokes = 0;

	TMap<TPair<TWeakObjectPtr<UInstancedStaticMeshComponent>, int32>, int32> RockHits;
	mutable TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> RockComponents;
	mutable float RockRefreshTime = -100.f;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Ghost;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GhostMID;

	TWeakObjectPtr<AAyBuildManager> ManagerRef;
	int32 GhostDef = INDEX_NONE;
	bool bGhostValid = false;
	FTransform GhostTransform;
	FTransform LastPlaced;
	float LastPlaceTime = -100.f;
	float LastPrimaryTime = -100.f;
	int32 LastPlacedDef = INDEX_NONE;
	float UserYaw = 0.f;
	int32 TiltStep = 0;
	struct FPendingPour { float Time; EAyGround Ground; FVector Point; float Liters; };
	TArray<FPendingPour> PendingPours;
	FText LastBlockedText;

	struct FQueuedPiece { int32 Def; FTransform Transform; };
	TArray<FQueuedPiece> HouseQueue;
	int32 HouseQueueNext = 0;
	float HouseQueueAccum = 0.f;
	bool ComputeHouseSite(FVector& OutCenter, float& OutYaw, bool& bOutValid) const;
	void UpdateHouseGhost();
	void TickHouseQueue(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> HouseGhost;
	bool bHouseSiteValid = false;
	FVector HouseCenter = FVector::ZeroVector;
	float HouseYaw = 0.f;
	float AutosaveTimer = 0.f;
	int32 SavedTerrainCounter = -1;
	int32 SavedPieceCounter = -1;
	float SavedInventoryTime = -1.f;
	bool bLoaded = false;
};
