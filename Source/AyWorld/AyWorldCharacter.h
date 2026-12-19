#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "AySurvivorAnimInstance.h"
#include "AyWorldCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class UAyAxeComponent;
class UAySurvivalComponent;
class UAyInventoryComponent;
class UAyCraftComponent;
class AAyAxePickup;
class AAyCreature;
class AAyHorse;
class AAyRiderNPC;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UUserWidget;
class USoundBase;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

UCLASS(abstract)
class AAyWorldCharacter : public ACharacter
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	class USpotLightComponent* Headlamp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	class UPointLightComponent* LampLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* LampViewModel;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* BodyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UAyAxeComponent* AxeComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UAyAxeComponent* KnifeComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UAyAxeComponent* MeatComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UAySurvivalComponent* SurvivalComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UAyInventoryComponent* InventoryComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UAyAxeComponent* ToolComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UAyCraftComponent* CraftComponent;

protected:

	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* JumpAction;

	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* MoveAction;

	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* LookAction;

	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MouseLookAction;

	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* SprintInputAction;

	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* InteractAction;

	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* ChopAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> HotbarScrollAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> HotbarNextAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> HotbarPreviousAction;

	UPROPERTY(Transient)
	TObjectPtr<class UInputMappingContext> HotbarMappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CallHorseAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RotatePieceAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TiltPieceAction;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> SlotActions;

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Movement", meta=(ClampMin="50", ClampMax="1000"))
	float BaseWalkSpeed = 440.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Movement", meta=(ClampMin="50", ClampMax="1500"))
	float BaseSprintSpeed = 860.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Movement", meta=(ClampMin="0", ClampMax="89"))
	float WalkableSlopeAngle = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Camera", meta=(ClampMin="100", ClampMax="220"))
	float EyeHeight = 170.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Camera", meta=(ClampMin="60", ClampMax="120"))
	float CameraFieldOfView = 85.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Camera")
	bool bHeadBobEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Camera", meta=(ClampMin="0.1", ClampMax="5"))
	float LookSensitivity = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Camera")
	FVector HeadBobCameraOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Movement", meta=(ClampMin="0.1", ClampMax="1"))
	float StrafeSpeedFactor = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Movement", meta=(ClampMin="0.1", ClampMax="1"))
	float BackwardSpeedFactor = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Movement", meta=(ClampMin="0.3", ClampMax="1"))
	float UphillSpeedFactor = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Movement", meta=(ClampMin="0", ClampMax="3"))
	float SpeedBlendTime = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Camera")
	float WalkStrideLength = 165.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Camera")
	float SprintStrideLength = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Camera")
	FVector WalkBobAmplitude = FVector(0.7f, 0.45f, 0.13f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Camera")
	float SprintBobScale = 1.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Camera")
	float StrafeLeanAngle = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Camera")
	float SprintFOVBoost = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Camera")
	float MaxLandingDip = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Body")
	FAySurvivorAnimSet SurvivorAnims;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Body")
	FName HiddenHeadBone = TEXT("Head");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Body")
	FVector BodyViewOffset = FVector(0.f, -4.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Body")
	TObjectPtr<class UMaterialInterface> BodyViewMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Body", meta=(ClampMin="0", ClampMax="60"))
	float BodyLookDownBackOffset = 26.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Body", meta=(ClampMin="0", ClampMax="80"))
	float BodyLookDownStartPitch = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Interaction")
	float InteractReach = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Body")
	FName AxeHiddenArmBone = TEXT("RightForeArm");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	float MeatHunger = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	float EatCooldown = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	TObjectPtr<USoundBase> EatSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival", meta=(ClampMin="0", ClampMax="5"))
	float ChewDuration = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival", meta=(ClampMin="0", ClampMax="12"))
	int32 ChewCount = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival", meta=(ClampMin="0", ClampMax="3"))
	float ChewAmplitude = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	TObjectPtr<USoundBase> LootSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Riding")
	TSubclassOf<AAyRiderNPC> RiderEventClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Riding")
	float RiderEventDelay = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Riding")
	TObjectPtr<USoundBase> WindLoop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Riding")
	TObjectPtr<USoundBase> MountSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Riding")
	TObjectPtr<USoundBase> WhistleSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Riding")
	TSoftObjectPtr<UMaterialInterface> SpeedLinesMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/VFX/Riding/M_PP_SpeedLines.M_PP_SpeedLines")));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Riding")
	float RideEyeAboveSeat = 72.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Riding")
	float RideEyeForward = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Riding")
	float RideFOVBoost = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Riding")
	float RideLookLimit = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Riding")
	FVector RideSeatAdjust = FVector(-6.f, 0.f, 0.f);

public:
	AAyWorldCharacter();

	UFUNCTION(BlueprintCallable, Category="AyWorld|Inventory")
	void AddWood(int32 Amount);

	UFUNCTION(BlueprintPure, Category="AyWorld|Inventory")
	int32 GetWood() const;

	UFUNCTION(BlueprintCallable, Category="AyWorld|Axe")
	void EquipAxe();

	UFUNCTION(BlueprintPure, Category="AyWorld|Axe")
	bool HasAxe() const;

	UFUNCTION(BlueprintCallable, Category="AyWorld|Inventory")
	void EquipItem(FName ItemId);

	UFUNCTION(BlueprintCallable, Category="AyWorld|Camera")
	void AddCameraKick(float PitchDeg, float RollDeg, float DropCm);

	bool GetInteractionPrompt(FText& OutAction) const;

	void SuppressFallDamage(float Seconds);

	bool GetInteractionHint(FText& OutHint) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Craft")
	bool bStartWithCraftTools = true;

	UAyAxeComponent* GetAxeComponent() const { return AxeComponent; }
	UAyAxeComponent* GetKnifeComponent() const { return KnifeComponent; }
	UAyAxeComponent* GetMeatComponent() const { return MeatComponent; }
	UAySurvivalComponent* GetSurvivalComponent() const { return SurvivalComponent; }
	UAyInventoryComponent* GetInventoryComponent() const { return InventoryComponent; }
	UAyCraftComponent* GetCraftComponent() const { return CraftComponent; }
	UAyAxeComponent* GetToolComponent() const { return ToolComponent; }

	UFUNCTION(Exec)
	void AyCraftKit();

	UFUNCTION(Exec)
	void AySave();

	UFUNCTION(Exec)
	void AyDigTest(int32 Count);

	UFUNCTION(Exec)
	void AyCraftReset();

	UFUNCTION(Exec)
	void AyTerrain();

	UFUNCTION(Exec)
	void AyCraftUse(int32 Times);

	UFUNCTION(Exec)
	void AyLook(float Pitch, float Yaw);

	UFUNCTION(Exec)
	void AyVitals(float Health, float Hunger, float Stamina);

	UFUNCTION(Exec)
	void AyGive(FName ItemId, int32 Count);

	UFUNCTION(Exec)
	void AyWildlife();

	UFUNCTION(Exec)
	void AyWildlifeEnable(bool bEnable);

	UFUNCTION(Exec)
	void AyRider();

	UFUNCTION(Exec)
	void AyHorseHere();

	UFUNCTION(Exec)
	void AyMount();

	UFUNCTION(Exec)
	void AyAutoRide(float Forward, float Right, bool bSpur, float Seconds);

	UFUNCTION(Exec)
	void AyDialogueChoose(int32 Index);

	UFUNCTION(Exec)
	void AyDialogueNext();

	UFUNCTION(Exec)
	void AyTeleport(float XMeters, float YMeters);

	UFUNCTION(BlueprintCallable, Category="AyWorld|Map")
	bool TravelTo(FVector2D Center, float Radius);

	bool TravelToPoint(FVector Point, float Yaw);

	float SecondsSinceTravel() const;

	UFUNCTION(BlueprintPure, Category="AyWorld|Riding")
	bool IsMounted() const { return MountedHorse.IsValid(); }

	AAyHorse* GetMountedHorse() const { return MountedHorse.Get(); }
	AAyHorse* GetOwnedHorse() const { return OwnedHorse.Get(); }
	void SetOwnedHorse(AAyHorse* Horse);
	void Mount(AAyHorse* Horse);
	void Dismount();

	void NotifyTreeFelled();

	void BeginDialogue(AActor* Speaker, UUserWidget* Widget);
	void EndDialogue();
	bool IsInDialogue() const { return bInDialogue; }

private:
	void PlaceAfterTravel(const FVector& Spot, float Yaw);
	float LastTravelTime = -1000.f;

public:

	void ShowNotice(const FText& Text, float Duration = 5.f);
	bool GetNotice(FText& OutText, float& OutAlpha) const;

	UFUNCTION(BlueprintCallable, Category="AyWorld|Camera")
	void SetHeadBobEnabled(bool bEnabled);

	UFUNCTION(BlueprintCallable, Category="AyWorld|Camera")
	void SetCameraFieldOfView(float NewFOV);

	UFUNCTION(BlueprintPure, Category="AyWorld|Movement")
	bool IsSprinting() const { return bSprinting; }

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Headlamp")
	FBox HeadlampZone = FBox(FVector(100200.0, 194700.0, 4400.0), FVector(130200.0, 273700.0, 25000.0));

	UFUNCTION(Exec)
	void AyHeadlamp(int32 Mode);

	UFUNCTION(BlueprintCallable, Category="AyWorld|Lamp")
	void GiveLamp();

	UFUNCTION(BlueprintPure, Category="AyWorld|Lamp")
	bool HasLamp() const { return bHasLamp; }

	UFUNCTION(Exec)
	void AyLamp(int32 Mode);

protected:
	int32 HeadlampMode = 1;
	bool bHasLamp = false;
	virtual void Landed(const FHitResult& Hit) override;

	void UpdateMovementSpeed(float DeltaSeconds);

	void UpdateCameraMotion(float DeltaSeconds);

	void UpdateBodyView();

	void MoveInput(const FInputActionValue& Value);

	void LookInput(const FInputActionValue& Value);

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprintStart();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprintEnd();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoInteract();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoChop();

	void HotbarNext();
	void HotbarPrevious();
	void HotbarScrollInput(const FInputActionValue& Value);
	void RotatePieceInput();
	void TiltPieceInput();
	void SelectSlotInput(int32 Slot);

	void ApplyActiveItem();

	bool TryConsumeActiveItem();

	void HandleMeatBite();

	void UpdateChewing(float DeltaSeconds);

	void HandleDeath();
	void Respawn();

	void UpdateInteraction();

	void UpdateRiding(float DeltaSeconds);
	void UpdateRidingCamera(float DeltaSeconds);
	void UpdateDialogueView(float DeltaSeconds);
	void CallHorse();
	void LaunchRiderEvent();

	void ApplyMovementSettings();
	void ApplyCameraAttachment();

	void ApplySurvivorBody();

	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

private:
	bool bSprinting = false;

	float StridePhase = 0.f;
	float BobWeight = 0.f;
	float SprintAlpha = 0.f;
	float BreathTime = 0.f;
	float LeanRoll = 0.f;
	float LandingOffset = 0.f;
	float LandingVelocity = 0.f;
	float PeakFallSpeed = 0.f;
	float NoFallDamageUntil = -1.f;

	FVector KickOffset = FVector::ZeroVector;
	FVector KickVelocity = FVector::ZeroVector;

	FTransform SpawnTransform;
	FTimerHandle RespawnTimer;

	TWeakObjectPtr<AAyAxePickup> FocusedPickup;
	TWeakObjectPtr<AAyHorse> FocusedHorse;
	TWeakObjectPtr<class AAyResourceField> FocusedResource;
	TWeakObjectPtr<class AAyWorkbench> FocusedWorkbench;
	TWeakObjectPtr<class AAyBuildDoor> FocusedDoor;
	int32 FocusedResourceIndex = INDEX_NONE;
	TWeakObjectPtr<AAyHorse> MountedHorse;
	TWeakObjectPtr<AAyHorse> OwnedHorse;
	TWeakObjectPtr<AActor> DialogueSpeaker;
	bool bInDialogue = false;
	bool bRiderEventDone = false;
	FTimerHandle RiderEventTimer;
	FVector2D RideMove = FVector2D::ZeroVector;
	float MountAlpha = 1.f;
	FVector MountFrom = FVector::ZeroVector;
	FVector RideHipsOffset = FVector(0.f, 0.f, 0.f);
	float RideFOV = 0.f;
	float RideRoll = 0.f;
	float RideShakeTime = 0.f;
	float RideSpeedAlpha = 0.f;
	float LastRideImpact = 0.f;
	FVector2D AutoRideMove = FVector2D::ZeroVector;
	bool bAutoRideSpur = false;
	float AutoRideUntil = -1.f;
	float CallHorseUntil = -1.f;
	FText NoticeText;
	float NoticeStart = -100.f;
	float NoticeDuration = 5.f;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> WindAudio;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SpeedLinesMID;
	TWeakObjectPtr<AAyCreature> FocusedCarcass;
	float LastEatTime = -100.f;
	float ChewTimeLeft = 0.f;
	int32 ChewsDone = 0;

	FName AppliedItem = NAME_None;

	bool IsSwingingWeapon() const;

	int32 AutoCraftUses = 0;
	float AutoCraftNext = 0.f;
	int32 PendingDigTest = 0;

public:

	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

};
