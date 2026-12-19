#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Riding/AyRiderPose.h"
#include "AyRiderNPC.generated.h"

class AAyHorse;
class AAyWorldCharacter;
class UAyDialogueAsset;
class UAyDialogueWidget;
class UAnimSequence;
class UAudioComponent;
class UCableComponent;
class UMaterialInterface;
class USkeletalMeshComponent;
class USoundBase;

USTRUCT(BlueprintType)
struct FAyRiderAnimSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	TObjectPtr<UAnimSequence> Sit = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	TObjectPtr<UAnimSequence> SitTalk = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	TObjectPtr<UAnimSequence> Wave = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	FName UpperBodyRoot = TEXT("Spine01");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	FName HeadBone = TEXT("Head");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	FName NeckBone = TEXT("neck");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Anims")
	FAyRiderPoseSettings Legs;
};

USTRUCT()
struct FAyRiderAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FAyRiderAnimProxy() = default;
	explicit FAyRiderAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	FAyRiderAnimSet Set;
	float Time = 0.f;
	float TalkWeight = 0.f;
	float WaveWeight = 0.f;
	float WaveTime = 0.f;
	float LookYaw = 0.f;
	float LookPitch = 0.f;
	float Bounce = 0.f;
};

UCLASS(Transient, NotBlueprintable)
class AYWORLD_API UAyRiderAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	FAyRiderAnimSet Set;
	float TalkTarget = 0.f;
	float WaveTarget = 0.f;
	float WaveStartTime = -1.f;
	float LookYaw = 0.f;
	float LookPitch = 0.f;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FAyRiderAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete static_cast<FAyRiderAnimProxy*>(InProxy); }
};

UENUM()
enum class EAyRiderPhase : uint8
{
	Approach,
	Halt,
	Talk,
	Farewell,
	Depart,
	Gone
};

UCLASS()
class AYWORLD_API AAyRiderNPC : public AActor
{
	GENERATED_BODY()

public:
	AAyRiderNPC();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	TSubclassOf<AAyHorse> MountClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	TSubclassOf<AAyHorse> GiftHorseClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	TObjectPtr<USkeletalMesh> RiderMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	FAyRiderAnimSet Anims;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	FName HipsBone = TEXT("Hips");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	float MeshYaw = -90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	FVector SeatAdjust = FVector(-4.f, 0.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	FName RopeHandBone = TEXT("LeftHand");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	TObjectPtr<UMaterialInterface> RopeMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	TObjectPtr<UAyDialogueAsset> Dialogue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	TSubclassOf<UAyDialogueWidget> DialogueWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	FVector2D SpawnDistance = FVector2D(16000.f, 5000.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	float StopDistance = 650.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rider")
	float VanishDistance = 45000.f;

	static AAyRiderNPC* LaunchEvent(UWorld* World, TSubclassOf<AAyRiderNPC> Class, AAyWorldCharacter* Player);

	virtual void Tick(float DeltaSeconds) override;

	AAyHorse* GetMount() const { return Mount.Get(); }
	AAyHorse* GetGiftHorse() const { return GiftHorse.Get(); }
	USkeletalMeshComponent* GetRiderMesh() const { return Mesh; }
	void HandleChoice(int32 Index);
	void HandleAdvance();

	FVector GetHeadLocation() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UCableComponent> Rope;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UAudioComponent> Voice;

private:
	void Setup(AAyWorldCharacter* InPlayer, const FVector& DepartTarget);
	void FollowSeat();
	void StartDialogue();
	void PlayLine(FName LineId);
	void OnLineFinished();
	void FinishPlayerReply();
	void FireEvent(FName Event);
	void EndDialogue();
	void ReleaseRope();
	float VoiceDuration(USoundBase* Sound, const FText& Text) const;

	UPROPERTY(Transient)
	TObjectPtr<UAyRiderAnimInstance> AnimInstance;

	UPROPERTY(Transient)
	TObjectPtr<UAyDialogueWidget> Widget;

	TWeakObjectPtr<AAyHorse> Mount;
	TWeakObjectPtr<AAyHorse> GiftHorse;
	TWeakObjectPtr<AAyWorldCharacter> Player;

	EAyRiderPhase Phase = EAyRiderPhase::Approach;
	float PhaseTime = 0.f;
	FVector DepartGoal = FVector::ZeroVector;
	FVector HipsOffset = FVector(0.f, 0.f, 95.f);
	bool bCalledOut = false;
	float StuckTime = 0.f;

	FName CurrentLine;
	FName PendingNext;
	bool bPlayerSpeaking = false;
	bool bWaitingChoice = false;
	float LineTimeLeft = 0.f;
	float PostLineDelay = -1.f;
	bool bDialogueDone = false;
};
