#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AyCreatureSpecies.generated.h"

class USkeletalMesh;
class USoundBase;

UENUM(BlueprintType)
enum class EAyCreatureBody : uint8
{
	Quadruped,
	Bird,
	Fish
};

UENUM(BlueprintType)
enum class EAyCreatureTemper : uint8
{
	Timid,
	Defensive,
	Wary,
	Aggressive
};

UENUM(BlueprintType)
enum class EAyRunGait : uint8
{
	Trot,
	Gallop,
	Bound
};

UCLASS(BlueprintType)
class AYWORLD_API UAyCreatureSpecies : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Identity")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Identity")
	TObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Identity")
	EAyCreatureBody Body = EAyCreatureBody::Quadruped;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Identity")
	EAyCreatureTemper Temper = EAyCreatureTemper::Timid;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Identity")
	FVector2D ScaleRange = FVector2D(0.92f, 1.08f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	float BodyHalfLength = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	float BodyRadius = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	float BodyCenterHeight = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Body")
	float MaxHealth = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	float WalkSpeed = 110.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	float RunSpeed = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	float Acceleration = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	float TurnRate = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	float MaxSlope = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	float WanderRadius = 4000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	float WalkStride = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	float RunStride = 420.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	EAyRunGait RunGait = EAyRunGait::Gallop;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	float StrideSpeedGain = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	FVector2D FootLift = FVector2D(10.f, 28.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	float FootFlex = 55.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	FVector2D BodyBob = FVector2D(1.5f, 7.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	float HeadNod = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	float GrazeNeckPitch = -70.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	float GrazeHeadPitch = -20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	float TailSway = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	bool bCanStandUp = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	FVector2D FlightHeight = FVector2D(6000.f, 15000.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	FVector2D CircleRadius = FVector2D(3000.f, 8000.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	float FlapRate = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	float GlideShare = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	float FlapAmplitude = 38.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Swim")
	FVector2D SwimDepth = FVector2D(25.f, 70.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Swim")
	float SwimWaveRate = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Swim")
	float SwimWaveAmplitude = 18.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Behaviour")
	float AlertDistance = 4000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Behaviour")
	float FleeDistance = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Behaviour")
	float CalmDistance = 7000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Behaviour")
	float GrazeShare = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Behaviour")
	float HerdRadius = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Behaviour")
	float AttackDamage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Behaviour")
	float AttackRange = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Behaviour")
	float AttackCooldown = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Behaviour")
	float ChargeTime = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TObjectPtr<USoundBase> CallSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	FVector2D CallInterval = FVector2D(40.f, 120.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	float CallRange = 40000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TObjectPtr<USoundBase> AlarmSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TObjectPtr<USoundBase> HurtSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TObjectPtr<USoundBase> AttackSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TObjectPtr<USoundBase> FleeSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	float SoundPitch = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot")
	int32 MeatCount = 3;
};
