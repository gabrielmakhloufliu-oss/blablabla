#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Wildlife/AyCreatureSpecies.h"
#include "AyCreatureAnimInstance.generated.h"

USTRUCT(BlueprintType)
struct FAyCreaturePoseInput
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	EAyCreatureBody Body = EAyCreatureBody::Quadruped;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float Speed = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float TurnRate = 0.f;

	float FootGround[4] = { 0.f, 0.f, 0.f, 0.f };

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float LookYaw = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float LookPitch = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float LookWeight = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float Graze = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float Alert = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float StandUp = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float Attack = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float Death = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float DeathSide = 1.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float HitAge = 100.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float FlapWeight = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float Climb = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float Dart = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	float Seed = 0.f;

	UPROPERTY(BlueprintReadWrite, Category="Pose")
	TObjectPtr<const UAyCreatureSpecies> Species;
};

struct FAyCreatureRig
{
	int32 Root = INDEX_NONE;
	int32 Pelvis = INDEX_NONE;
	int32 Spine[2] = { INDEX_NONE, INDEX_NONE };
	int32 Chest = INDEX_NONE;
	int32 Neck[2] = { INDEX_NONE, INDEX_NONE };
	int32 Head = INDEX_NONE;
	int32 Tail[4] = { INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE };
	int32 Leg[4][5];
	int32 Wing[2][4];
	int32 Fish[8];

	FAyCreatureRig();
};

class FAyCreatureAnimProxy : public FAnimInstanceProxy
{
public:
	FAyCreatureAnimProxy() = default;
	explicit FAyCreatureAnimProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	void ResolveRig(const FBoneContainer& Bones, FAyCreatureRig& Rig) const;

	FAyCreaturePoseInput In;

	float Time = 0.f;
	float GaitPhase = 0.f;
	float FlapPhase = 0.f;
	float SwimPhase = 0.f;
	float RunBlend = 0.f;
	float StepWeight = 0.f;
	float CycleFreq = 0.f;
	float Dt = 0.f;
	float Ground[4] = { 0.f, 0.f, 0.f, 0.f };
	bool bGroundInit = false;
};

UCLASS(Transient, NotBlueprintable)
class AYWORLD_API UAyCreatureAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	FAyCreaturePoseInput PoseInput;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;
};
