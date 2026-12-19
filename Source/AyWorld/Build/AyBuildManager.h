#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Chop/AyDebrisBurst.h"
#include "AyBuildManager.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class USoundBase;

UENUM(BlueprintType)
enum class EAyPlaceMode : uint8
{
	Snap,
	Log,
	Physics,
	Door
};

USTRUCT(BlueprintType)
struct FAyPieceDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build")
	FName Item;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build")
	FVector Size = FVector(100.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build")
	EAyPlaceMode Mode = EAyPlaceMode::Snap;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build")
	float StackFactor = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build")
	bool bCanTilt = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build")
	TObjectPtr<USoundBase> PlaceSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build")
	TObjectPtr<USoundBase> BreakSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build")
	FAyDebrisParams BreakFX;
};

USTRUCT()
struct FAyPlacedPiece
{
	GENERATED_BODY()

	UPROPERTY() int32 Def = INDEX_NONE;
	UPROPERTY() FTransform Transform;
	UPROPERTY() int32 Instance = INDEX_NONE;
	UPROPERTY() TObjectPtr<AActor> Actor;
	bool IsValid() const { return Def != INDEX_NONE; }
};

UCLASS(NotBlueprintable, NotPlaceable)
class AYWORLD_API AAyBuildManager : public AActor
{
	GENERATED_BODY()

public:
	AAyBuildManager();

	static AAyBuildManager* Get(UWorld* World, const TArray<FAyPieceDef>& Defs);

	const TArray<FAyPieceDef>& GetDefs() const { return Defs; }
	int32 FindDef(FName Item) const;

	int32 AddPiece(int32 Def, const FTransform& Transform);

	int32 PieceFromHit(const FHitResult& Hit) const;

	int32 RemovePiece(int32 Id);

	const FAyPlacedPiece* GetPiece(int32 Id) const { return Pieces.IsValidIndex(Id) && Pieces[Id].IsValid() ? &Pieces[Id] : nullptr; }

	bool Overlaps(const FTransform& Transform, const FVector& HalfExtent) const;

	int32 GetPieceCount() const;

	int32 GetChangeCounter() const { return ChangeCounter; }

	const TArray<FAyPlacedPiece>& GetPieces() const { return Pieces; }

private:
	UInstancedStaticMeshComponent* GetComponent(int32 Def);

	UPROPERTY()
	TArray<FAyPieceDef> Defs;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Components;

	UPROPERTY()
	TArray<FAyPlacedPiece> Pieces;

	int32 ChangeCounter = 0;

	TArray<TArray<int32>> InstanceOwners;
};

UCLASS(NotBlueprintable, NotPlaceable)
class AYWORLD_API AAySettlingPiece : public AActor
{
	GENERATED_BODY()

public:
	AAySettlingPiece();
	void Init(int32 InDef, const FAyPieceDef& Def, const FTransform& From, const FTransform& To);
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY()
	TObjectPtr<USoundBase> LandSound;

	int32 Def = INDEX_NONE;
	FTransform From;
	FTransform To;
	FVector WobbleAxis = FVector::ForwardVector;
	float Age = 0.f;
	bool bLanded = false;
};

UCLASS(NotBlueprintable, NotPlaceable)
class AYWORLD_API AAyBuildDoor : public AActor
{
	GENERATED_BODY()

public:
	AAyBuildDoor();
	void Init(const FAyPieceDef& Def);
	void Toggle();
	bool IsOpen() const { return bOpen; }
	virtual void Tick(float DeltaSeconds) override;

	int32 PieceId = INDEX_NONE;

private:
	UPROPERTY()
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Leaf;

	UPROPERTY()
	TObjectPtr<USoundBase> Sound;

	bool bOpen = false;
	float Angle = 0.f;
};
