#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Wildlife/AyCreatureAnimInstance.h"
#include "AyHorse.generated.h"

class UAyCreatureSpecies;
class USkeletalMeshComponent;
class UCapsuleComponent;
class UAudioComponent;
class USoundBase;
class USoundAttenuation;
class AAyWorldCharacter;

UENUM(BlueprintType)
enum class EAyHorseDrive : uint8
{
	Idle,
	Player,
	Goal,
	Led
};

UCLASS()
class AYWORLD_API AAyHorse : public AActor
{
	GENERATED_BODY()

public:
	AAyHorse();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse")
	TObjectPtr<UAyCreatureSpecies> Species;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse")
	bool bRideable = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gaits")
	float WalkSpeed = 170.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gaits")
	float TrotSpeed = 430.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gaits")
	float CanterSpeed = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gaits")
	float GallopSpeed = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gaits")
	float FullGallopSpeed = 2700.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gaits")
	float FullGallopBuildTime = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gaits")
	float Acceleration = 950.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gaits")
	float Braking = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gaits")
	FVector2D TurnRate = FVector2D(150.f, 62.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gaits")
	float MaxSlope = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gaits")
	float MaxWadeDepth = 240.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Gaits")
	float JumpVelocity = 520.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Saddle")
	FName SeatBone = TEXT("spine_02");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Saddle")
	FVector SeatOffset = FVector(-12.f, 0.f, 26.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Saddle")
	FName HeadBone = TEXT("head");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Sound")
	TObjectPtr<USoundBase> WalkLoop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Sound")
	TObjectPtr<USoundBase> TrotLoop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Sound")
	TObjectPtr<USoundBase> GallopLoop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Sound")
	TObjectPtr<USoundBase> SplashLoop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Sound")
	TObjectPtr<USoundBase> WhinnySound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Sound")
	TObjectPtr<USoundBase> SnortSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Horse|Sound")
	TObjectPtr<USoundBase> RearSound;

	void SetRiderInput(const FVector2D& Move, float CameraYaw, bool bSpur);
	void Jump();

	void SetGoal(const FVector& InGoal, float InMaxSpeed, float InStopDistance);

	void SetLeader(AActor* InLeader, float InRopeLength);

	void SetDrive(EAyHorseDrive InDrive);
	EAyHorseDrive GetDrive() const { return Drive; }

	void SetPlayerRider(AAyWorldCharacter* InRider);
	AAyWorldCharacter* GetPlayerRider() const { return PlayerRider.Get(); }

	FTransform GetSeatTransform() const;
	FVector GetHeadLocation() const;
	USkeletalMeshComponent* GetMesh() const { return Mesh; }

	UFUNCTION(BlueprintPure, Category="Horse")
	float GetSpeed() const { return Speed; }

	float GetYaw() const { return Yaw; }
	float GetTurnRateNow() const { return TurnRateNow; }
	float GetFullGallopAlpha() const;
	float GetGaitPhase() const { return GaitPhase; }
	float GetGaitFrequency() const { return GaitFreq; }
	bool IsAirborne() const { return bAirborne; }
	bool IsWading() const { return WadeDepth > 5.f; }
	float GetImpact() const { return Impact; }

	UFUNCTION(BlueprintCallable, Category="Horse")
	FString GetDebugString() const;

	void PlayWhinny();
	void PlaySnort();

	bool IsRearing() const { return RearTime > 0.f; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UCapsuleComponent> BodyCapsule;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UAudioComponent> HoofWalk;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UAudioComponent> HoofTrot;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UAudioComponent> HoofGallop;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UAudioComponent> Splash;

private:
	void ApplySpecies();
	void ThinkPlayer(float Dt, float& OutYaw, float& OutSpeed);
	void ThinkGoal(float Dt, float& OutYaw, float& OutSpeed);
	void ThinkLed(float Dt, float& OutYaw, float& OutSpeed);
	void ThinkIdle(float Dt, float& OutYaw, float& OutSpeed);
	void Move(float Dt, float WantYaw, float WantSpeed);
	bool Probe(const FVector& From, const FVector& Dir, float Distance, FVector* OutBlockNormal = nullptr) const;
	bool AssistDodge(const FVector& Loc, const FVector& Dir, float Look, float Step, float Dt, FVector& OutLoc);
	bool Ground(const FVector& At, float& OutZ, FVector* OutNormal = nullptr) const;
	float WaterDepthAt(const FVector& At, float GroundZ) const;
	void UpdateFeet(float Dt);
	void UpdatePose(float Dt);
	void UpdateAudio(float Dt);
	void PlayOneShot(USoundBase* Sound, float Volume = 1.f);

	UPROPERTY(Transient)
	TObjectPtr<UAyCreatureAnimInstance> AnimInstance;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Attenuation;

	EAyHorseDrive Drive = EAyHorseDrive::Idle;
	TWeakObjectPtr<AAyWorldCharacter> PlayerRider;
	TWeakObjectPtr<AActor> Leader;
	float RopeLength = 350.f;

	FVector2D RiderMove = FVector2D::ZeroVector;
	float RiderCameraYaw = 0.f;
	bool bSpur = false;
	float SpurTime = 0.f;
	bool bJumpQueued = false;

	FVector Goal = FVector::ZeroVector;
	float GoalMaxSpeed = 1800.f;
	float GoalStop = 300.f;
	float AvoidYaw = 0.f;
	float AvoidTime = 0.f;
	float ProbeTimer = 0.f;
	bool bProbeOk = true;

	float Speed = 0.f;
	float Yaw = 0.f;
	float TurnRateNow = 0.f;
	float GroundZ = 0.f;
	bool bHasGround = false;
	bool bAirborne = false;
	float AirZ = 0.f;
	float VelZ = 0.f;
	float WadeDepth = 0.f;
	float Impact = 0.f;
	float RearTime = 0.f;
	float GaitPhase = 0.f;
	float GaitFreq = 0.f;
	float RunBlend = 0.f;
	float IdleTime = 0.f;
	float NextSnort = 8.f;
	float LookYawGoal = 0.f;
	float NextLook = 0.f;
	mutable FString LastBlock;
	float DodgeSign = 1.f;
	FVector2D WorldMin = FVector2D(-1e7f, -1e7f);
	FVector2D WorldMax = FVector2D(1e7f, 1e7f);

	FAyCreaturePoseInput Pose;
	float FootTimer = 0.f;
	float FootGround[4] = { 0.f, 0.f, 0.f, 0.f };
	FVector FootLocal[4];
	bool bFeetValid = false;
	FTransform SeatLocal = FTransform::Identity;
	bool bSeatValid = false;
};
