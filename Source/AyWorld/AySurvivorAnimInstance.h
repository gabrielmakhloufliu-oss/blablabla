#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Riding/AyRiderPose.h"
#include "AySurvivorAnimInstance.generated.h"

class UAnimSequence;

USTRUCT(BlueprintType)
struct FAySurvivorAnimSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	TObjectPtr<UAnimSequence> Idle = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	TObjectPtr<UAnimSequence> Walk = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	TObjectPtr<UAnimSequence> WalkBackward = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	TObjectPtr<UAnimSequence> Run = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	TObjectPtr<UAnimSequence> Sprint = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	TObjectPtr<UAnimSequence> Jump = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	TObjectPtr<UAnimSequence> Sit = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	FAyRiderPoseSettings RiderLegs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Speeds")
	float WalkSpeed = 160.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Speeds")
	float RunSpeed = 440.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Speeds")
	float SprintSpeed = 860.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Speeds")
	float WalkBackwardSpeed = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Jump", meta=(ClampMin="0", ClampMax="1"))
	float JumpStartFraction = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Jump", meta=(ClampMin="0", ClampMax="1"))
	float JumpHoldFraction = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Blend", meta=(ClampMin="0.5", ClampMax="30"))
	float BlendSpeed = 7.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Directional")
	FName PelvisBone = TEXT("Hips");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Directional")
	FName SpineBone = TEXT("Spine");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Directional", meta=(ClampMin="0", ClampMax="90"))
	float MaxLegYaw = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Directional", meta=(ClampMin="0.5", ClampMax="30"))
	float LegYawSpeed = 8.f;
};

USTRUCT()
struct FAySurvivorAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FAySurvivorAnimProxy() = default;
	explicit FAySurvivorAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	enum ELayer : int32 { Idle, Walk, WalkBackward, Run, Sprint, Jump, Sit, Num };

	struct FLayer
	{
		const UAnimSequence* Anim = nullptr;
		float Time = 0.f;
		float Weight = 0.f;
		float FacingFix = 0.f;
	};
	TArray<FLayer, TInlineAllocator<ELayer::Num>> Layers;

	TMap<const UAnimSequence*, float> FacingFixCache;
	float MeasureFacingFix(const UAnimSequence* Anim, FName PelvisBone);
	void ApplyLegYaw(FCompactPose& Pose, FCompactPoseBoneIndex Pelvis, FCompactPoseBoneIndex Spine) const;

	FName PelvisBone;
	FName SpineBone;
	float LegYaw = 0.f;

	float Weights[ELayer::Num] = { 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
	float RiderWeight = 0.f;
	FAyRiderPoseSettings RiderLegs;
	float CyclePhase = 0.f;
	float IdleTime = 0.f;
	float JumpTime = 0.f;
	bool bWasFalling = false;
};

UCLASS(Transient, NotBlueprintable)
class UAySurvivorAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FAySurvivorAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete static_cast<FAySurvivorAnimProxy*>(InProxy); }
};
