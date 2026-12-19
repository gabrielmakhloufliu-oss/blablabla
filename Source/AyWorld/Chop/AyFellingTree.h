#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Chop/AyDebrisBurst.h"
#include "AyFellingTree.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class USoundBase;
class USoundAttenuation;
class UMaterialInterface;
class AAyWorldCharacter;

USTRUCT(BlueprintType)
struct FAyChoppableTreeDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tree")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tree")
	float TrunkRadius = 22.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tree")
	float CutHeight = 55.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tree", meta=(ClampMin="1", ClampMax="30"))
	int32 HitsToFell = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tree", meta=(ClampMin="0"))
	int32 WoodYield = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tree", meta=(ClampMin="0", ClampMax="1"))
	float CanopyStart = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tree")
	FAyDebrisParams Foliage;
};

USTRUCT(BlueprintType)
struct FAyChopFX
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	FAyDebrisParams Chips;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	FAyDebrisParams ChipDust;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	FAyDebrisParams FallDust;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	TMap<TObjectPtr<UMaterialInterface>, TObjectPtr<UMaterialInterface>> FadeMaterials;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	TObjectPtr<USoundBase> ChopSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	TObjectPtr<USoundBase> FallSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	float FallSoundCrashTime = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	TObjectPtr<USoundBase> WoodSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	TObjectPtr<USoundAttenuation> Attenuation = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	TObjectPtr<UStaticMesh> StumpMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	float StumpRadius = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	float CreakTime = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	float SettleTime = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FX")
	float VanishTime = 1.4f;
};

UCLASS(NotBlueprintable)
class AYWORLD_API AAyFellingTree : public AActor
{
	GENERATED_BODY()

public:
	AAyFellingTree();

	void Init(const FAyChoppableTreeDef& InDef, const FAyChopFX& InFX, const FTransform& InstanceTransform, AAyWorldCharacter* InFeller);

	bool ReceiveChop(const FVector& HitPoint, const FVector& FromLocation);

	bool IsStanding() const { return State == EState::Standing; }

	FVector GetBase() const { return BaseLocation; }
	float GetTrunkRadius() const { return TrunkRadiusWorld; }
	float GetCutHeight() const { return CutHeightWorld; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere, Category="Tree")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, Category="Tree")
	TObjectPtr<UStaticMeshComponent> TreeMesh;

private:
	enum class EState : uint8 { Standing, Creaking, Falling, Settled, Vanishing };

	void BeginCreak();
	void BeginFall();
	void OnGroundImpact();
	void BeginVanish();
	void FinishVanish();
	float ComputeStopAngle() const;
	float SimulateImpactTime(float Theta0, float Omega0) const;
	void SpawnStump();
	void PlaySound(USoundBase* Sound, const FVector& At, float Volume = 1.f, float Pitch = 1.f, float StartTime = 0.f) const;

	FAyChoppableTreeDef Def;
	FAyChopFX FX;
	TWeakObjectPtr<AAyWorldCharacter> Feller;

	EState State = EState::Standing;
	int32 HitsLeft = 1;
	float StateTime = 0.f;

	FVector BaseLocation = FVector::ZeroVector;
	FVector HingeLocation = FVector::ZeroVector;
	float TrunkRadiusWorld = 20.f;
	float CutHeightWorld = 50.f;
	float TreeHeight = 2000.f;
	float InstanceScale = 1.f;

	FVector WobbleAxis = FVector::RightVector;
	float WobbleAngle = 0.f;
	float WobbleVel = 0.f;

	FVector FallAxis = FVector::RightVector;
	FVector FallDir = FVector::ForwardVector;
	float Theta = 0.f;
	float Omega = 0.f;
	float StopAngle = UE_HALF_PI;
	int32 Bounces = 0;
	bool bImpactDone = false;

	float FallSoundDelay = -1.f;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> FadeInstances;
};
