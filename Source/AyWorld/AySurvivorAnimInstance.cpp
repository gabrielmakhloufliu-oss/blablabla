#include "AySurvivorAnimInstance.h"
#include "AyWorldCharacter.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	float SegmentAlpha(float Value, float A, float B)
	{
		return FMath::Clamp((Value - A) / FMath::Max(B - A, 1.f), 0.f, 1.f);
	}

	float HeadingDeg(const FQuat& Q)
	{
		const FVector Fwd = Q.RotateVector(FVector::ForwardVector);
		return FMath::RadiansToDegrees(FMath::Atan2(Fwd.Y, Fwd.X));
	}

	FCompactPoseBoneIndex FindCompactBone(const FBoneContainer& Bones, FName Name)
	{
		const int32 MeshIndex = Bones.GetReferenceSkeleton().FindBoneIndex(Name);
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	}

	void YawBone(FCompactPose& Pose, FCompactPoseBoneIndex Bone, float Deg)
	{
		if (Bone.IsValid() && !FMath::IsNearlyZero(Deg))
		{
			FTransform& T = Pose[Bone];
			T.SetRotation((FQuat(FVector::UpVector, FMath::DegreesToRadians(Deg)) * T.GetRotation()).GetNormalized());
		}
	}
}

float FAySurvivorAnimProxy::MeasureFacingFix(const UAnimSequence* Anim, FName Pelvis)
{
	if (const float* Cached = FacingFixCache.Find(Anim))
	{
		return *Cached;
	}
	float Fix = 0.f;
	const USkeleton* AnimSkeleton = Anim->GetSkeleton();
	const int32 Index = AnimSkeleton ? AnimSkeleton->GetReferenceSkeleton().FindBoneIndex(Pelvis) : INDEX_NONE;
	if (Index != INDEX_NONE)
	{
		const float RefHeading = HeadingDeg(AnimSkeleton->GetReferenceSkeleton().GetRefBonePose()[Index].GetRotation());
		const int32 Samples = 16;
		float Sum = 0.f;
		for (int32 i = 0; i < Samples; ++i)
		{
			FTransform T;
			Anim->GetBoneTransform(T, FSkeletonPoseBoneIndex(Index), FAnimExtractContext(double(Anim->GetPlayLength() * i / Samples)), false);
			Sum += FMath::FindDeltaAngleDegrees(RefHeading, HeadingDeg(T.GetRotation()));
		}
		Fix = -Sum / Samples;
	}
	FacingFixCache.Add(Anim, Fix);
	return Fix;
}

void FAySurvivorAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	Layers.Reset();

	const AAyWorldCharacter* Character = Cast<AAyWorldCharacter>(InAnimInstance->TryGetPawnOwner());
	if (!Character)
	{
		return;
	}
	const FAySurvivorAnimSet& Set = Character->SurvivorAnims;
	const UAnimSequence* Anims[ELayer::Num] = { Set.Idle, Set.Walk, Set.WalkBackward, Set.Run, Set.Sprint, Set.Jump, Set.Sit };
	const bool bMounted = Character->IsMounted() && Set.Sit;
	RiderLegs = Set.RiderLegs;

	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	const FVector Velocity = Movement ? Movement->Velocity : FVector::ZeroVector;
	const float Speed = Velocity.Size2D();
	const float Forward = FVector::DotProduct(Velocity.GetSafeNormal2D(), Character->GetActorForwardVector());
	const bool bFalling = Movement && Movement->IsFalling();
	const float Right = FVector::DotProduct(Velocity.GetSafeNormal2D(), Character->GetActorRightVector());
	PelvisBone = Set.PelvisBone;
	SpineBone = Set.SpineBone;

	float Target[ELayer::Num] = {};
	if (bMounted)
	{
		Target[Sit] = 1.f;
	}
	else if (bFalling && Anims[Jump])
	{
		Target[Jump] = 1.f;
	}
	else if (Forward < -0.3f && Anims[WalkBackward])
	{
		const float Move = SegmentAlpha(Speed, 10.f, Set.WalkBackwardSpeed);
		Target[Idle] = 1.f - Move;
		Target[WalkBackward] = Move;
	}
	else if (Speed < Set.WalkSpeed)
	{
		const float Move = SegmentAlpha(Speed, 10.f, Set.WalkSpeed);
		Target[Idle] = 1.f - Move;
		Target[Walk] = Move;
	}
	else if (Speed < Set.RunSpeed)
	{
		const float A = SegmentAlpha(Speed, Set.WalkSpeed, Set.RunSpeed);
		Target[Walk] = 1.f - A;
		Target[Run] = A;
	}
	else
	{
		const float A = SegmentAlpha(Speed, Set.RunSpeed, Set.SprintSpeed);
		Target[Run] = 1.f - A;
		Target[Sprint] = A;
	}
	for (int32 i = 1; i < ELayer::Num; ++i)
	{
		if (!Anims[i])
		{
			Target[Idle] += Target[i];
			Target[i] = 0.f;
		}
	}

	float TargetLegYaw = 0.f;
	if (!bMounted && !bFalling && Speed > 30.f)
	{
		const float MoveDeg = FMath::RadiansToDegrees(FMath::Atan2(Right, Forward));
		TargetLegYaw = Forward < -0.3f && Anims[WalkBackward] ? FMath::FindDeltaAngleDegrees(180.f, MoveDeg) : MoveDeg;
		TargetLegYaw = FMath::Clamp(TargetLegYaw, -Set.MaxLegYaw, Set.MaxLegYaw);
	}
	LegYaw = FMath::Lerp(LegYaw, TargetLegYaw, 1.f - FMath::Exp(-Set.LegYawSpeed * DeltaSeconds));

	const float Blend = 1.f - FMath::Exp(-Set.BlendSpeed * DeltaSeconds);
	float Total = 0.f;
	for (int32 i = 0; i < ELayer::Num; ++i)
	{
		Weights[i] = FMath::Lerp(Weights[i], Target[i], Blend);
		Total += Weights[i];
	}
	if (Total <= UE_KINDA_SMALL_NUMBER)
	{
		Weights[Idle] = Total = 1.f;
	}

	const float RefSpeeds[ELayer::Num] = { 0.f, Set.WalkSpeed, Set.WalkBackwardSpeed, Set.RunSpeed, Set.SprintSpeed, 0.f, 0.f };
	float PhaseRate = 0.f;
	float CycleWeight = 0.f;
	for (int32 i : { Walk, WalkBackward, Run, Sprint })
	{
		if (Anims[i] && Weights[i] > 0.f)
		{
			const float Rate = FMath::Clamp(Speed / FMath::Max(RefSpeeds[i], 1.f), 0.6f, 1.4f);
			PhaseRate += Weights[i] * Rate / FMath::Max(Anims[i]->GetPlayLength(), 0.05f);
			CycleWeight += Weights[i];
		}
	}
	if (CycleWeight > 0.f)
	{
		CyclePhase = FMath::Fmod(CyclePhase + DeltaSeconds * PhaseRate / CycleWeight, 1.f);
	}
	IdleTime += DeltaSeconds;

	if (Anims[Jump])
	{
		const float Length = Anims[Jump]->GetPlayLength();
		if (bFalling && !bWasFalling)
		{
			JumpTime = Set.JumpStartFraction * Length;
		}
		JumpTime = bFalling
			? FMath::Min(JumpTime + DeltaSeconds, Set.JumpHoldFraction * Length)
			: FMath::Min(JumpTime + DeltaSeconds, Length);
	}
	bWasFalling = bFalling;

	for (int32 i = 0; i < ELayer::Num; ++i)
	{
		const float W = Weights[i] / Total;
		if (Anims[i] && W > 0.01f)
		{
			const float Length = Anims[i]->GetPlayLength();
			float Time = CyclePhase * Length;
			if (i == Idle || i == Sit)
			{
				Time = FMath::Fmod(IdleTime, FMath::Max(Length, 0.05f));
			}
			else if (i == Jump)
			{
				Time = JumpTime;
			}
			Layers.Add({ Anims[i], Time, W, MeasureFacingFix(Anims[i], Set.PelvisBone) });
		}
	}
	float Kept = 0.f;
	for (const FLayer& L : Layers)
	{
		Kept += L.Weight;
	}
	for (FLayer& L : Layers)
	{
		L.Weight /= FMath::Max(Kept, UE_KINDA_SMALL_NUMBER);
	}
	RiderWeight = Weights[Sit] / Total;
}

bool FAySurvivorAnimProxy::Evaluate(FPoseContext& Output)
{
	const int32 Count = Layers.Num();
	if (Count == 0)
	{
		Output.ResetToRefPose();
		return true;
	}
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FCompactPoseBoneIndex Pelvis = FindCompactBone(Bones, PelvisBone);
	if (Count == 1)
	{
		FAnimationPoseData PoseData(Output);
		Layers[0].Anim->GetAnimationPose(PoseData, FAnimExtractContext(double(Layers[0].Time), false));
		YawBone(Output.Pose, Pelvis, Layers[0].FacingFix);
		ApplyLegYaw(Output.Pose, Pelvis, FindCompactBone(Bones, SpineBone));
		AyRiderPose::Apply(Output.Pose, RiderLegs, RiderWeight);
		return true;
	}

	TArray<FCompactPose, TInlineAllocator<ELayer::Num>> Poses;
	TArray<FBlendedCurve, TInlineAllocator<ELayer::Num>> Curves;
	TArray<UE::Anim::FStackAttributeContainer, TInlineAllocator<ELayer::Num>> Attributes;
	TArray<float, TInlineAllocator<ELayer::Num>> LayerWeights;
	Poses.SetNum(Count);
	Curves.SetNum(Count);
	Attributes.SetNum(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		Poses[i].SetBoneContainer(&Output.Pose.GetBoneContainer());
		Curves[i].InitFrom(Output.Curve);
		FAnimationPoseData PoseData(Poses[i], Curves[i], Attributes[i]);
		Layers[i].Anim->GetAnimationPose(PoseData, FAnimExtractContext(double(Layers[i].Time), false));
		YawBone(Poses[i], Pelvis, Layers[i].FacingFix);
		LayerWeights.Add(Layers[i].Weight);
	}
	FAnimationPoseData OutData(Output);
	FAnimationRuntime::BlendPosesTogether(Poses, Curves, Attributes, LayerWeights, OutData);
	ApplyLegYaw(Output.Pose, Pelvis, FindCompactBone(Bones, SpineBone));
	AyRiderPose::Apply(Output.Pose, RiderLegs, RiderWeight);
	return true;
}

void FAySurvivorAnimProxy::ApplyLegYaw(FCompactPose& Pose, FCompactPoseBoneIndex Pelvis, FCompactPoseBoneIndex Spine) const
{
	if (!Pelvis.IsValid() || FMath::IsNearlyZero(LegYaw, 0.1f))
	{
		return;
	}
	const FQuat Yaw(FVector::UpVector, FMath::DegreesToRadians(LegYaw));
	const FQuat Hips = Pose[Pelvis].GetRotation();
	Pose[Pelvis].SetRotation((Yaw * Hips).GetNormalized());
	if (Spine.IsValid())
	{
		FTransform& S = Pose[Spine];
		S.SetRotation((Hips.Inverse() * Yaw.Inverse() * Hips * S.GetRotation()).GetNormalized());
		S.SetTranslation((Hips.Inverse() * Yaw.Inverse() * Hips).RotateVector(S.GetTranslation()));
	}
}
