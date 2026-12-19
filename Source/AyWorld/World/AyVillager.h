#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AyVillager.generated.h"

class UCapsuleComponent;
class USkeletalMeshComponent;
class UAnimSequence;
class USoundBase;
class UAudioComponent;
class UAyDialogueAsset;
class UAyDialogueWidget;

UENUM()
enum class EAyVillagerState : uint8
{
	Idle,
	Walk,
	Greet,
	Talk
};

UCLASS()
class AYWORLD_API AAyVillager : public AActor
{
	GENERATED_BODY()

public:
	AAyVillager();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Villager")
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Villager")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	TObjectPtr<UAnimSequence> IdleAnim;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	TObjectPtr<UAnimSequence> WalkAnim;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	TObjectPtr<UAnimSequence> TalkAnim;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	TArray<TObjectPtr<USoundBase>> GreetingVoices;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	TArray<FText> GreetingTexts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	TObjectPtr<UAyDialogueAsset> Dialogue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	TSubclassOf<UAyDialogueWidget> DialogueWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	float WanderRadius = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	float WalkSpeed = 115.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	float GreetDistance = 520.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	float MeshYaw = -90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Villager")
	float WalkAnimSpeed = 120.f;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	void HandleChoice(int32 Index);
	void HandleAdvance();

private:
	void StartDialogue();
	void PlayLine(FName LineId);
	void OnLineFinished();
	void FinishPlayerReply();
	void FireEvent(FName Event);
	void EndDialogue();
	float VoiceDuration(USoundBase* Sound, const FText& Text) const;

	UPROPERTY(Transient)
	TObjectPtr<UAyDialogueWidget> Widget;

	UPROPERTY(VisibleAnywhere, Category="Villager")
	TObjectPtr<UAudioComponent> Voice;

	FName CurrentLine;
	FName PendingNext;
	float LineTimeLeft = 0.f;
	float PostLineDelay = -1.f;
	bool bWaitingChoice = false;
	bool bPlayerSpeaking = false;
	bool bDialogueDone = false;
	bool bMapGiven = false;

	void SetState(EAyVillagerState NewState);
	void PickTarget();
	bool SnapToGround(FVector& InOut) const;

	EAyVillagerState State = EAyVillagerState::Idle;
	FVector Home = FVector::ZeroVector;
	FVector Target = FVector::ZeroVector;
	float StateTime = 0.f;
	float StateDuration = 3.f;
	float GreetCooldown = 0.f;
	float StuckTime = 0.f;
	FRandomStream Rng;
};
