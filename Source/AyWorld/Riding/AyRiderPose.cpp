#include "Riding/AyRiderPose.h"
#include "Animation/AnimTypes.h"

namespace
{
	FCompactPoseBoneIndex Find(const FBoneContainer& Bones, FName Name)
	{
		const int32 MeshIndex = Bones.GetReferenceSkeleton().FindBoneIndex(Name);
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	}

	FTransform ComponentSpace(const FCompactPose& Pose, FCompactPoseBoneIndex Bone)
	{
		FTransform T = Pose[Bone];
		FCompactPoseBoneIndex P = Pose.GetParentBoneIndex(Bone);
		while (P.IsValid())
		{
			T = T * Pose[P];
			P = Pose.GetParentBoneIndex(P);
		}
		return T;
	}

	void AimBone(FCompactPose& Pose, FCompactPoseBoneIndex Bone, FCompactPoseBoneIndex Child, const FVector& Desired, float Weight)
	{
		if (!Bone.IsValid() || !Child.IsValid())
		{
			return;
		}
		const FTransform BoneCS = ComponentSpace(Pose, Bone);
		const FVector ChildCS = (Pose[Child] * BoneCS).GetLocation();
		const FVector Cur = (ChildCS - BoneCS.GetLocation()).GetSafeNormal();
		if (Cur.IsNearlyZero())
		{
			return;
		}
		const FQuat Delta = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Cur, Desired.GetSafeNormal()), Weight);
		const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Bone);
		const FQuat ParentRot = Parent.IsValid() ? ComponentSpace(Pose, Parent).GetRotation() : FQuat::Identity;
		const FQuat NewCS = Delta * BoneCS.GetRotation();
		Pose[Bone].SetRotation((ParentRot.Inverse() * NewCS).GetNormalized());
	}
}

void AyRiderPose::Apply(FCompactPose& Pose, const FAyRiderPoseSettings& S, float Weight)
{
	if (Weight <= 0.01f)
	{
		return;
	}
	const FBoneContainer& Bones = Pose.GetBoneContainer();
	const FVector Fwd = S.MeshForward.GetSafeNormal();
	const FVector Up = FVector::UpVector;
	const FVector RightV = FVector::CrossProduct(Up, Fwd).GetSafeNormal();
	const FName Thighs[2] = { S.LeftThigh, S.RightThigh };
	const FName Shins[2] = { S.LeftShin, S.RightShin };
	const FName Feet[2] = { S.LeftFoot, S.RightFoot };
	for (int32 i = 0; i < 2; ++i)
	{
		const FCompactPoseBoneIndex Thigh = Find(Bones, Thighs[i]);
		const FCompactPoseBoneIndex Shin = Find(Bones, Shins[i]);
		const FCompactPoseBoneIndex Foot = Find(Bones, Feet[i]);
		if (!Thigh.IsValid() || !Shin.IsValid() || !Foot.IsValid())
		{
			continue;
		}
		const float SideSign = FVector::DotProduct(ComponentSpace(Pose, Thigh).GetLocation(), RightV) >= 0.f ? 1.f : -1.f;
		const FVector Side = RightV * SideSign;
		const float Spread = FMath::DegreesToRadians(S.ThighSpread);
		const float Drop = FMath::DegreesToRadians(S.ThighDrop);
		const FVector ThighDir = Fwd * FMath::Cos(Drop) * FMath::Cos(Spread) + Side * FMath::Sin(Spread) - Up * FMath::Sin(Drop) * FMath::Cos(Spread);
		AimBone(Pose, Thigh, Shin, ThighDir, Weight);
		const float Back = FMath::DegreesToRadians(S.ShinBack);
		const float ShinOut = FMath::DegreesToRadians(S.ShinSpread);
		const FVector ShinDir = -Up * FMath::Cos(Back) - Fwd * FMath::Sin(Back) + Side * FMath::Sin(ShinOut);
		AimBone(Pose, Shin, Foot, ShinDir, Weight);
	}
}

void AyRiderPose::BlendSubtree(FCompactPose& Pose, const FCompactPose& Layer, FName RootBone, float Weight)
{
	if (Weight <= 0.01f)
	{
		return;
	}
	const FBoneContainer& Bones = Pose.GetBoneContainer();
	const FCompactPoseBoneIndex RootIdx = Find(Bones, RootBone);
	if (!RootIdx.IsValid())
	{
		return;
	}
	for (FCompactPoseBoneIndex B : Pose.ForEachBoneIndex())
	{
		bool bIn = false;
		for (FCompactPoseBoneIndex P = B; P.IsValid(); P = Pose.GetParentBoneIndex(P))
		{
			if (P == RootIdx)
			{
				bIn = true;
				break;
			}
		}
		if (bIn)
		{
			FTransform T = Pose[B];
			T.BlendWith(Layer[B], Weight);
			Pose[B] = T;
		}
	}
}

void AyRiderPose::AddLook(FCompactPose& Pose, FName Bone, float YawDeg, float PitchDeg, const FVector& MeshForward)
{
	const FBoneContainer& Bones = Pose.GetBoneContainer();
	const FCompactPoseBoneIndex Idx = Find(Bones, Bone);
	if (!Idx.IsValid() || (FMath::IsNearlyZero(YawDeg, 0.1f) && FMath::IsNearlyZero(PitchDeg, 0.1f)))
	{
		return;
	}
	const FVector Fwd = MeshForward.GetSafeNormal();
	const FVector RightV = FVector::CrossProduct(FVector::UpVector, Fwd).GetSafeNormal();
	const FQuat Look = FQuat(FVector::UpVector, FMath::DegreesToRadians(YawDeg)) * FQuat(RightV, FMath::DegreesToRadians(-PitchDeg));
	const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Idx);
	const FQuat ParentRot = Parent.IsValid() ? ComponentSpace(Pose, Parent).GetRotation() : FQuat::Identity;
	const FQuat BoneCS = ParentRot * Pose[Idx].GetRotation();
	Pose[Idx].SetRotation((ParentRot.Inverse() * (Look * BoneCS)).GetNormalized());
}
