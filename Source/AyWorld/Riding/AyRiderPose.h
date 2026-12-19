#pragma once

#include "CoreMinimal.h"
#include "BonePose.h"
#include "AyRiderPose.generated.h"

USTRUCT(BlueprintType)
struct FAyRiderPoseSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	FName LeftThigh = TEXT("LeftUpLeg");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	FName RightThigh = TEXT("RightUpLeg");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	FName LeftShin = TEXT("LeftLeg");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	FName RightShin = TEXT("RightLeg");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	FName LeftFoot = TEXT("LeftFoot");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	FName RightFoot = TEXT("RightFoot");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	float ThighSpread = 24.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	float ThighDrop = 38.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	float ShinBack = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	float ShinSpread = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	FVector MeshForward = FVector(0.f, 1.f, 0.f);
};

namespace AyRiderPose
{
	void Apply(FCompactPose& Pose, const FAyRiderPoseSettings& S, float Weight);

	void BlendSubtree(FCompactPose& Pose, const FCompactPose& Layer, FName RootBone, float Weight);

	void AddLook(FCompactPose& Pose, FName Bone, float YawDeg, float PitchDeg, const FVector& MeshForward);
}
