#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Disaster/AyDisasterTypes.h"
#include "AyDisasterDirector.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UAudioComponent;
class UDecalComponent;
class UMaterialInstanceDynamic;
class AAyTornado;
class AAyCreature;

struct FAyTreeRef
{
	TWeakObjectPtr<UInstancedStaticMeshComponent> Comp;
	int32 Index = INDEX_NONE;
	FTransform Xf;
	float Height = 1000.f;
	bool bGone = false;
	bool bBurning = false;
	bool bMass = false;
};

UENUM()
enum class EAyFlyerMode : uint8
{
	Orbit,
	Ballistic,
	Topple,
	Float,
	Rest
};

USTRUCT()
struct FAyFlyer
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Comp = nullptr;
	TWeakObjectPtr<AActor> Actor;
	TWeakObjectPtr<AAyTornado> Tornado;
	EAyFlyerMode Mode = EAyFlyerMode::Ballistic;
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	FQuat Rot = FQuat::Identity;
	FVector Spin = FVector::ZeroVector;
	FVector CenterOffset = FVector::ZeroVector;
	float Radius = 100.f;
	float OrbitAngle = 0.f, OrbitRadius = 0.f, OrbitHeight = 0.f, OrbitClimb = 0.f, ReleaseHeight = 0.f;
	FVector ToppleAxis = FVector::ZeroVector;
	float ToppleAngle = 0.f, ToppleRate = 0.f;
	FVector Pivot = FVector::ZeroVector;
	float Age = 0.f;
	float RestAge = 0.f;
	float Glow = 0.f;
	bool bTree = false;
};

USTRUCT()
struct FAyFireCell
{
	GENERATED_BODY()

	FVector Base = FVector::ZeroVector;
	float Height = 800.f;
	float Start = 0.f;
	float Duration = 18.f;
	int32 Tree = INDEX_NONE;
	int32 Flame = INDEX_NONE;
	int32 Smoke = INDEX_NONE;
	bool bSpread = false;
	bool bCharred = false;
};

UCLASS(NotBlueprintable, NotPlaceable)
class AYWORLD_API AAyDisasterDirector : public AActor
{
	GENERATED_BODY()

public:
	AAyDisasterDirector();

	static AAyDisasterDirector* Get(const UObject* WorldContext);

	virtual void Tick(float DeltaSeconds) override;

	void Arm(EAyDisaster Disaster);
	EAyDisaster GetArmed() const { return Armed; }
	bool ConsumeClick();
	void Launch(EAyDisaster Disaster);
	bool GetAimPoint(FVector& OutPoint, FVector& OutNormal) const;
	void CalmAll();
	int32 RepairTerrain();

	void SetLaserFiring(bool bFire);
	bool bLaserEnabled = true;

	void RefreshTrees(bool bForce = false);
	void QueryTrees(const FVector& Center, float Radius, TArray<int32>& Out);
	const FAyTreeRef& GetTree(int32 I) const { return Trees[I]; }
	FAyFlyer* TakeTree(int32 I, EAyFlyerMode Mode);
	void ClearPlants(const FVector& Center, float Radius);

	FAyFlyer* AddFlyer(UStaticMesh* Mesh, UMaterialInterface* Material, const FTransform& Xf, EAyFlyerMode Mode, const FVector& Velocity);
	FAyFlyer* AddCreatureFlyer(AAyCreature* Creature, EAyFlyerMode Mode, const FVector& Velocity);
	int32 CountTornadoFlyers(const AAyTornado* Tornado) const;
	void ReleaseTornado(const AAyTornado* Tornado);

	void Ignite(const FVector& Center, float Radius, int32 MaxTrees = 400, bool bGroundFire = true);
	void AddGroundFire(const FVector& At, float Size, float Duration);
	void AddScorch(const FVector& At, float Size, float Glow, float Yaw = -1.f, float Length = 0.f);
	int32 GetBurningCount() const { return Fires.Num(); }
	void Extinguish(float WaterZ);

	float FloodZ = -UE_BIG_NUMBER;
	FVector FloodCurrent = FVector::ZeroVector;
	FVector FloodFront = FVector::ZeroVector;
	FVector FloodDir = FVector::ZeroVector;
	bool IsFlooded(const FVector& P) const
	{
		return FloodZ > -1e8f && (FloodDir.IsNearlyZero() || FVector::DotProduct(P - FloodFront, FloodDir) < 0.f);
	}

	bool GroundZ(const FVector2D& XY, float& OutZ) const;

	void ShakePlayer(const FVector& At, float Strength, float Range);

protected:
	virtual void BeginPlay() override;

private:
	void TickFlyers(float Dt);
	void TickFires(float Dt);
	void TickLaser(float Dt);
	void TickAim(float Dt);
	void TickPlants();
	void KeepPlayerAboveGround();
	void BurnTree(FAyFireCell& Cell);
	int32 AllocInstance(UInstancedStaticMeshComponent* ISM, TArray<int32>& Free, const FTransform& Xf, const TArray<float>& Data);
	void FreeInstance(UInstancedStaticMeshComponent* ISM, TArray<int32>& Free, int32 Index);
	UInstancedStaticMeshComponent* MakeISM(UStaticMesh* Mesh, UMaterialInterface* Mat, int32 NumCustom, bool bShadow);
	void LaserCut(const FVector& A, const FVector& B, float Dist, const FVector& BeamDir);

	TArray<FAyTreeRef> Trees;
	TMap<FIntPoint, TArray<int32>> TreeGrid;
	TMap<TWeakObjectPtr<UInstancedStaticMeshComponent>, TMap<int32, int32>> TreeByInstance;
	TSet<TWeakObjectPtr<UInstancedStaticMeshComponent>> DirtyComps;
	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> PlantComps;
	float TreesRefreshed = -100.f;
	int32 TreeCompCount = 0;
	TArray<FVector4> PendingPlants;

	UPROPERTY(Transient) TArray<FAyFlyer> Flyers;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> FlyerPool;

	UPROPERTY(Transient) TArray<FAyFireCell> Fires;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> FlameISM;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> SmokeISM;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> CharredISM;
	TArray<int32> FreeFlames, FreeSmoke;
	TArray<TPair<float, int32>> SmokeExpiry;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> FireLights;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> FireAudio;
	float LightTimer = 0.f;
	TArray<TWeakObjectPtr<UDecalComponent>> Decals;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BeamCore;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BeamGlow;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BeamImpact;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> BeamLight;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> LaserAudio;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> LaserBurnAudio;
	bool bLaserFiring = false;
	float LaserAlpha = 0.f;
	bool bHasLastCut = false;
	FVector LastCut = FVector::ZeroVector;
	float ScarAccum = 0.f;
	float CutBudget = 0.f;
	float LaserSparkTimer = 0.f;

	EAyDisaster Armed = EAyDisaster::None;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> TargetRing;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> TargetMID;
};
