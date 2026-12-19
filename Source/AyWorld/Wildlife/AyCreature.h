#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Wildlife/AyCreatureAnimInstance.h"
#include "AyCreature.generated.h"

class UAyCreatureSpecies;
class USkeletalMeshComponent;
class UCapsuleComponent;
class USoundBase;
class USoundAttenuation;
class AAyWildlifeDirector;
class AAyWorldCharacter;

UENUM(BlueprintType)
enum class EAyCreatureState : uint8
{
	Idle,
	Graze,
	Wander,
	Alert,
	Flee,
	Watch,
	Warn,
	Charge,
	Hide,
	Fly,
	Swim,
	Dead
};

UCLASS(NotBlueprintable)
class AYWORLD_API AAyCreature : public AActor
{
	GENERATED_BODY()

public:
	AAyCreature();

	void Init(const UAyCreatureSpecies* InSpecies, AAyWildlifeDirector* InDirector, int32 InGroup, const FVector& InHome, float InScale, int32 InSeed);

	bool ReceiveHit(float Damage, const FVector& HitPoint, AActor* HitInstigator);

	bool TestHit(const FVector& Start, const FVector& Dir, float Length, float Tolerance, FVector& OutPoint, float& OutDistance) const;

	bool HasMeat() const { return State == EAyCreatureState::Dead && MeatLeft > 0 && DeathAlpha >= 1.f; }

	int32 TakeMeat();

	void OnGroupAlert(const FVector& ThreatLocation, bool bProvoked);

	UFUNCTION(BlueprintCallable, Category="AyWorld|Wildlife")
	void SetTreadmill(float InSpeed) { TreadmillSpeed = InSpeed; }

	void ApplyViewLod(float Distance);

	void SetLeash(float InLeash) { WanderR = InLeash; }

	void SetDormant(bool bInDormant);

	UFUNCTION(BlueprintPure, Category="AyWorld|Wildlife")
	bool IsDead() const { return State == EAyCreatureState::Dead; }
	bool IsDormant() const { return bDormant; }
	int32 GetGroupIndex() const { return GroupIndex; }
	const UAyCreatureSpecies* GetSpecies() const { return Species; }
	UFUNCTION(BlueprintPure, Category="AyWorld|Wildlife")
	EAyCreatureState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category="AyWorld|Wildlife")
	FVector GetBodyCenter() const;

	FText GetLootPrompt() const;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UCapsuleComponent> BodyCapsule;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category="Wildlife")
	TObjectPtr<const UAyCreatureSpecies> Species;

private:
	void Think(float Dt, AAyWorldCharacter* Player);
	void SetState(EAyCreatureState NewState, float Duration = -1.f);
	void PickWanderTarget();
	FVector GroupCenter() const;

	void MoveGround(float Dt);
	void MoveFly(float Dt);
	void MoveSwim(float Dt, AAyWorldCharacter* Player);
	bool ProbeGround(const FVector& From, const FVector& Dir, float Distance, bool bAllowFarFromHome) const;
	bool TraceGround(const FVector& At, FVector& OutPoint, FVector& OutNormal) const;
	void UpdateFeet(float Dt);
	void UpdatePose(float Dt);
	void UpdateDeath(float Dt);

	void PlaySound(USoundBase* Sound, float Volume = 1.f, float RangeScale = 1.f);

	UPROPERTY(Transient)
	TObjectPtr<UAyCreatureAnimInstance> AnimInstance;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Attenuation;

	TWeakObjectPtr<AAyWildlifeDirector> Director;
	int32 GroupIndex = INDEX_NONE;
	FVector Home = FVector::ZeroVector;
	float Scale = 1.f;
	float SeedF = 0.f;
	FRandomStream Rng;

	EAyCreatureState State = EAyCreatureState::Idle;
	float StateTime = 0.f;
	float StateDuration = 5.f;
	float Health = 100.f;
	int32 MeatLeft = 0;
	bool bDormant = false;
	bool bProvoked = false;

	FVector MoveTarget = FVector::ZeroVector;
	FVector Threat = FVector::ZeroVector;
	TWeakObjectPtr<AActor> ThreatActor;
	float AttackCooldownLeft = 0.f;
	float AttackAnim = 0.f;
	bool bAttackHitDone = false;
	float NextCallTime = 0.f;
	float NextLookChange = 0.f;
	float LookYawGoal = 0.f;
	float LastHitTime = -100.f;
	float LastAlarmTime = -100.f;
	float DeathAlpha = 0.f;
	float DeathSide = 1.f;
	float DeadTime = 0.f;

	float Speed = 0.f;
	float DesiredSpeed = 0.f;
	float Yaw = 0.f;
	float DesiredYaw = 0.f;
	float TurnRateNow = 0.f;
	float ProbeTimer = 0.f;
	float GroundZ = 0.f;
	bool bHasGround = false;
	float AvoidYaw = 0.f;
	float AvoidTime = 0.f;

	FVector FlyCenter = FVector::ZeroVector;
	float FlyAngle = 0.f;
	float FlyRadius = 5000.f;
	float FlyAltitude = 8000.f;
	float FlapWeight = 0.f;
	float FlapTimer = 0.f;
	float Bank = 0.f;
	float Climb = 0.f;

	float Dart = 0.f;
	float DartTime = 0.f;
	FVector DartDir = FVector::ZeroVector;
	float JumpTime = -1.f;
	FVector JumpStart = FVector::ZeroVector;
	float NextJump = 0.f;
	float SwimZ = 0.f;

	FAyCreaturePoseInput Pose;
	float FootTimer = 0.f;
	float FootGround[4] = { 0.f, 0.f, 0.f, 0.f };
	FVector FootLocal[4];
	bool bFeetValid = false;
	float TreadmillSpeed = -1.f;
	float WanderR = 4000.f;
	bool bSeen = true;
	bool bShadow = true;
};
