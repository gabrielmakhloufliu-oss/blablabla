#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Chop/AyFellingTree.h"
#include "Chop/AyDebrisBurst.h"
#include "AyAxeComponent.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class USoundBase;
class AAyWorldCharacter;

UENUM(BlueprintType)
enum class EAyAxeEase : uint8
{
	InOut,
	In,
	Out,
	Linear
};

USTRUCT(BlueprintType)
struct FAyAxeSwingKey
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Swing")
	float Time = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Swing")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Swing")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Swing")
	EAyAxeEase Ease = EAyAxeEase::InOut;
};

struct FAyTreeTarget
{
	TWeakObjectPtr<UInstancedStaticMeshComponent> Component;
	int32 Instance = INDEX_NONE;
	TWeakObjectPtr<AAyFellingTree> Felling;
	int32 DefIndex = INDEX_NONE;
	FVector HitPoint = FVector::ZeroVector;
	float Distance = 0.f;

	bool IsValid() const { return Felling.IsValid() || (Component.IsValid() && Instance != INDEX_NONE); }
};

UCLASS(ClassGroup=(AyWorld), meta=(BlueprintSpawnableComponent))
class AYWORLD_API UAyAxeComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UAyAxeComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	TObjectPtr<UStaticMesh> ViewModelMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	FTransform MeshOffset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	FVector HoldLocation = FVector(38.f, 24.f, -30.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	FRotator HoldRotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	FVector SprintLocation = FVector(-4.f, 4.f, -10.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	FRotator SprintRotation = FRotator(-25.f, 10.f, 10.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	TArray<FAyAxeSwingKey> SwingKeys;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	float ImpactTime = 0.56f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	TArray<FAyAxeSwingKey> RecoilKeys;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	float HitStopTime = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	float EquipTime = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	float Reach = 210.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	float MaxStrikeHeight = 230.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	float LookSway = 0.012f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	float WalkBob = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	bool bAimForearmAtElbow = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	FVector ElbowLocation = FVector(25.f, 42.f, -78.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe", meta=(ClampMin="0", ClampMax="1"))
	float ElbowFollow = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	FVector GripForearmDir = FVector(-1.f, 0.f, -0.1f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	FVector GripHandleDir = FVector(-0.33f, 0.f, 0.94f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	TObjectPtr<USoundBase> SwingSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	bool bChopsTrees = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Axe")
	bool bStrikes = true;

	FSimpleMulticastDelegate OnImpact;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Creatures")
	float CreatureDamage = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Creatures")
	float CreatureTolerance = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Creatures")
	TObjectPtr<USoundBase> FleshHitSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Creatures")
	FAyDebrisParams BloodFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Trees")
	TArray<FAyChoppableTreeDef> Trees;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Trees")
	FAyChopFX FX;

	UFUNCTION(BlueprintCallable, Category="AyWorld|Axe")
	void Equip();

	UFUNCTION(BlueprintCallable, Category="AyWorld|Axe")
	bool Unequip();

	UFUNCTION(BlueprintPure, Category="AyWorld|Axe")
	bool IsEquipped() const { return bEquipped; }

	UFUNCTION(BlueprintCallable, Category="AyWorld|Axe")
	bool StartSwing();

	UFUNCTION(BlueprintPure, Category="AyWorld|Axe")
	bool IsSwinging() const { return bSwinging; }

	void ConfirmHit(float StopScale = 1.f)
	{
		bHit = true;
		HitStopLeft = HitStopTime * StopScale;
	}

	FVector GetViewModelLocation() const;

	UFUNCTION(BlueprintPure, Category="AyWorld|Axe")
	bool HasTreeInReach() const { return bTreeInReach; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	bool FindTarget(FAyTreeTarget& Out) const;
	class AAyCreature* FindCreature(FVector& OutPoint, float& OutDistance) const;
	void RefreshTreeComponents();
	void ResolveImpact();
	FTransform EvaluateTrack(const TArray<FAyAxeSwingKey>& Keys, float Time, const FTransform& StartOverride, bool bUseStart) const;
	AAyWorldCharacter* GetCharacter() const;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ViewModel;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> TreeComponents;

	TArray<TWeakObjectPtr<AAyFellingTree>> ActiveTrees;

	bool bEquipped = false;
	float EquipAlpha = 0.f;

	bool bSwinging = false;
	bool bImpactResolved = false;
	bool bHit = false;
	float SwingTime = 0.f;
	float RecoilTime = 0.f;
	float HitStopLeft = 0.f;
	FTransform ImpactPose;

	bool bTreeInReach = false;
	float TargetQueryTimer = 0.f;
	float TreeRefreshTimer = 0.f;

	FRotator LastControlRotation = FRotator::ZeroRotator;
	FVector2D LookLag = FVector2D::ZeroVector;
	float BobPhase = 0.f;
	float BobWeight = 0.f;
	float SprintBlend = 0.f;
	float IdleTime = 0.f;
};
