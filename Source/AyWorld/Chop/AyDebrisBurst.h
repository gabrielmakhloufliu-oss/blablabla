#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AyDebrisBurst.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;

UENUM(BlueprintType)
enum class EAyDebrisMotion : uint8
{
	Ballistic,
	Flutter,
	Drift,
	Homing
};

USTRUCT(BlueprintType)
struct FAyDebrisParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	TObjectPtr<UMaterialInterface> Material = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	EAyDebrisMotion Motion = EAyDebrisMotion::Ballistic;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris", meta=(ClampMin="0", ClampMax="256"))
	int32 Count = 12;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	FVector2D Speed = FVector2D(250.f, 550.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris", meta=(ClampMin="0", ClampMax="180"))
	float ConeAngle = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	FVector2D Size = FVector2D(0.8f, 1.3f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	FVector ShapeScale = FVector(0.045f, 0.02f, 0.006f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	FVector2D Life = FVector2D(2.f, 3.5f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	float Gravity = 980.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	float Drag = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris", meta=(ClampMin="0", ClampMax="1"))
	float Bounce = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	float Spin = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	float Grow = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	float FadeIn = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	float FadeOut = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	bool bShrinkOut = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris", meta=(ClampMin="0", ClampMax="1"))
	float Opacity = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	float HomingDelay = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debris")
	float HomingAccel = 4000.f;

	bool IsValid() const { return Mesh != nullptr && Count > 0; }
};

UCLASS(NotBlueprintable)
class AYWORLD_API AAyDebrisBurst : public AActor
{
	GENERATED_BODY()

public:
	AAyDebrisBurst();

	static AAyDebrisBurst* Spawn(UWorld* World, const FAyDebrisParams& Params, const FVector& Origin, const FVector& Direction,
		const FVector& SpawnExtent = FVector::ZeroVector, const FVector& SpawnLine = FVector::ZeroVector,
		USceneComponent* Target = nullptr, const FVector& TargetLocation = FVector::ZeroVector);

	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere, Category="Debris")
	TObjectPtr<UInstancedStaticMeshComponent> Instances;

private:
	struct FParticle
	{
		FVector Pos;
		FVector Vel;
		FQuat Rot;
		FVector SpinAxis;
		float SpinRate;
		float Age;
		float Life;
		float Scale;
		float GroundZ;
		float Phase;
		bool bResting;
	};

	void Init(const FAyDebrisParams& InParams, const FVector& Origin, const FVector& Direction, const FVector& SpawnExtent,
		const FVector& SpawnLine, USceneComponent* InTarget, const FVector& InTargetLocation);
	float TraceGround(const FVector& At) const;

	FAyDebrisParams Params;
	TArray<FParticle> Particles;
	TArray<FTransform> Transforms;
	TWeakObjectPtr<USceneComponent> Target;
	FVector TargetLocation = FVector::ZeroVector;
};
