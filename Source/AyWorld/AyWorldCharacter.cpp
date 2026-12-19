#include "AyWorldCharacter.h"
#include "Disaster/AyDisasterDirector.h"
#include "UI/AyUserSettings.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AyWorld.h"
#include "Chop/AyAxeComponent.h"
#include "Chop/AyAxePickup.h"
#include "Wildlife/AyCreature.h"
#include "Wildlife/AyWildlifeDirector.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Survival/AySurvivalComponent.h"
#include "Inventory/AyInventoryComponent.h"
#include "Build/AyCraftComponent.h"
#include "Build/AyCraftTypes.h"
#include "Build/AyTerrainSubsystem.h"
#include "Build/AyWorkbench.h"
#include "Build/AyBuildManager.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "TimerManager.h"
#include "Riding/AyHorse.h"
#include "Riding/AyRiderNPC.h"
#include "World/AyVillager.h"
#include "Inventory/AyResourceField.h"
#include "AyWorldPlayerController.h"
#include "EngineUtils.h"
#include "Components/AudioComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Blueprint/UserWidget.h"
#include "Framework/Application/SlateApplication.h"

AAyWorldCharacter::AAyWorldCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);

	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;

	Headlamp = CreateDefaultSubobject<USpotLightComponent>(TEXT("Headlamp"));
	Headlamp->SetupAttachment(FirstPersonCameraComponent);
	Headlamp->SetRelativeLocation(FVector(40.0f, -25.0f, -22.0f));
	Headlamp->SetIntensityUnits(ELightUnits::Candelas);
	Headlamp->SetIntensity(2200.0f);
	Headlamp->SetLightColor(FLinearColor(1.0f, 0.86f, 0.66f));
	Headlamp->SetAttenuationRadius(6500.0f);
	Headlamp->SetInnerConeAngle(25.0f);
	Headlamp->SetOuterConeAngle(70.0f);
	Headlamp->SetSourceRadius(15.0f);
	Headlamp->SetCastShadows(true);
	Headlamp->SetVisibility(false);

	LampLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("LampLight"));
	LampLight->SetupAttachment(FirstPersonCameraComponent);
	LampLight->SetRelativeLocation(FVector(40.0f, -25.0f, -22.0f));
	LampLight->SetIntensityUnits(ELightUnits::Candelas);
	LampLight->SetIntensity(1400.0f);
	LampLight->SetLightColor(FLinearColor(1.0f, 0.8f, 0.55f));
	LampLight->SetAttenuationRadius(3500.0f);
	LampLight->SetSourceRadius(6.0f);
	LampLight->SetSoftSourceRadius(10.0f);
	LampLight->SetCastShadows(true);
	LampLight->SetVisibility(false);

	LampViewModel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LampViewModel"));
	LampViewModel->SetupAttachment(FirstPersonCameraComponent);
	LampViewModel->SetRelativeLocation(FVector(60.0f, -30.0f, -40.0f));
	LampViewModel->SetRelativeScale3D(FVector(0.45f));
	LampViewModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LampViewModel->SetCastShadow(false);
	LampViewModel->SetOnlyOwnerSee(true);
	LampViewModel->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	LampViewModel->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LanternMesh(TEXT("/Game/Art/Cave/Cave2/Camp/SM_Camp_Lantern"));
	if (LanternMesh.Succeeded())
	{
		LampViewModel->SetStaticMesh(LanternMesh.Object);
	}
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;
	FirstPersonCameraComponent->FieldOfView = CameraFieldOfView;

	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
	GetMesh()->bCastHiddenShadow = true;

	BodyMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body Mesh"));
	BodyMesh->SetupAttachment(GetMesh());
	BodyMesh->SetOnlyOwnerSee(true);
	BodyMesh->SetCastShadow(false);
	BodyMesh->SetCollisionProfileName(FName("NoCollision"));
	BodyMesh->SetVisibility(false);

	AxeComponent = CreateDefaultSubobject<UAyAxeComponent>(TEXT("Axe"));
	AxeComponent->SetupAttachment(FirstPersonCameraComponent);

	KnifeComponent = CreateDefaultSubobject<UAyAxeComponent>(TEXT("Knife"));
	KnifeComponent->SetupAttachment(FirstPersonCameraComponent);
	KnifeComponent->bChopsTrees = false;

	MeatComponent = CreateDefaultSubobject<UAyAxeComponent>(TEXT("Meat"));
	MeatComponent->SetupAttachment(FirstPersonCameraComponent);
	MeatComponent->bChopsTrees = false;
	MeatComponent->bStrikes = false;

	ToolComponent = CreateDefaultSubobject<UAyAxeComponent>(TEXT("Tool"));
	ToolComponent->SetupAttachment(FirstPersonCameraComponent);
	ToolComponent->bChopsTrees = false;
	ToolComponent->bStrikes = false;

	CraftComponent = CreateDefaultSubobject<UAyCraftComponent>(TEXT("Craft"));

	SurvivalComponent = CreateDefaultSubobject<UAySurvivalComponent>(TEXT("Survival"));
	InventoryComponent = CreateDefaultSubobject<UAyInventoryComponent>(TEXT("Inventory"));

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);
	BaseEyeHeight = EyeHeight - 96.0f;

	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->GroundFriction = 6.0f;
	GetCharacterMovement()->AirControl = 0.5f;
	GetCharacterMovement()->JumpZVelocity = 380.0f;
	GetCharacterMovement()->MaxStepHeight = 45.0f;
	ApplyMovementSettings();
}

void AAyWorldCharacter::BeginPlay()
{
	if (UAyUserSettings* S = UAyUserSettings::GetAySettings())
	{
		CameraFieldOfView = S->FieldOfView;
		bHeadBobEnabled = S->bHeadBob;
		LookSensitivity = S->MouseSensitivity;
	}
	Super::BeginPlay();
	ApplyMovementSettings();
	ApplyCameraAttachment();
	ApplySurvivorBody();
	if (FirstPersonCameraComponent)
	{
		FirstPersonCameraComponent->SetFieldOfView(CameraFieldOfView);
	}
	SpawnTransform = GetActorTransform();
	if (InventoryComponent)
	{
		InventoryComponent->OnActiveSlotChanged.AddWeakLambda(this, [this](int32) { ApplyActiveItem(); });
		if (bStartWithCraftTools)
		{
			for (const FName& Tool : { UAyInventoryComponent::AxeId, AyItems::Shovel, AyItems::Pickaxe, AyItems::Rake, AyItems::Bucket,
				AyItems::Saw, AyItems::Chisel, AyItems::Hammer, AyItems::Manual, AyItems::HouseKit, AyItems::Compass })
			{
				if (InventoryComponent->CountItem(Tool) == 0)
				{
					InventoryComponent->AddItem(Tool, 1);
				}
			}
			ApplyActiveItem();
		}
	}
	if (SurvivalComponent)
	{
		SurvivalComponent->OnDeath.AddUObject(this, &AAyWorldCharacter::HandleDeath);
	}
	if (MeatComponent)
	{
		MeatComponent->OnImpact.AddUObject(this, &AAyWorldCharacter::HandleMeatBite);
	}
	WindAudio = NewObject<UAudioComponent>(this, TEXT("WindAudio"));
	WindAudio->bAutoActivate = false;
	WindAudio->bAllowSpatialization = false;
	WindAudio->bIsUISound = false;
	WindAudio->SetupAttachment(GetCapsuleComponent());
	WindAudio->RegisterComponent();
	WindAudio->SetSound(WindLoop);
}

void AAyWorldCharacter::ApplyMovementSettings()
{
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		if (!HasActorBegunPlay())
		{
			Movement->MaxWalkSpeed = BaseWalkSpeed;
		}
		Movement->SetWalkableFloorAngle(WalkableSlopeAngle);
		Movement->MaxAcceleration = 1000.0f;
		Movement->BrakingDecelerationWalking = 1400.0f;
	}
}

void AAyWorldCharacter::ApplyCameraAttachment()
{
	if (!FirstPersonCameraComponent)
	{
		return;
	}
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FirstPersonCameraComponent->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, EyeHeight - HalfHeight) + HeadBobCameraOffset, FRotator::ZeroRotator);
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->ClearAdditiveOffset();
}

void AAyWorldCharacter::ApplySurvivorBody()
{
	USkeletalMesh* BodyAsset = GetMesh()->GetSkeletalMeshAsset();
	if (!BodyMesh || !BodyAsset || !SurvivorAnims.Idle)
	{
		return;
	}
	GetMesh()->SetAnimInstanceClass(UAySurvivorAnimInstance::StaticClass());
	BodyMesh->SetSkeletalMesh(BodyAsset);
	BodyMesh->SetAnimInstanceClass(UAySurvivorAnimInstance::StaticClass());
	BodyMesh->SetRelativeLocation(BodyViewOffset);
	BodyMesh->HideBoneByName(HiddenHeadBone, PBO_None);
	if (BodyViewMaterial)
	{
		for (int32 i = 0; i < BodyMesh->GetNumMaterials(); ++i)
		{
			BodyMesh->SetMaterial(i, BodyViewMaterial);
		}
	}
	BodyMesh->SetVisibility(true);
	if (FirstPersonMesh)
	{
		FirstPersonMesh->SetVisibility(false);
		FirstPersonMesh->SetComponentTickEnabled(false);
	}
}

void AAyWorldCharacter::UpdateBodyView()
{
	if (!BodyMesh || !BodyMesh->IsVisible())
	{
		return;
	}
	const float LookDown = FMath::Max(-FRotator::NormalizeAxis(GetControlRotation().Pitch), 0.f);
	const float Alpha = FMath::Clamp((LookDown - BodyLookDownStartPitch) / FMath::Max(90.f - BodyLookDownStartPitch, 1.f), 0.f, 1.f);
	BodyMesh->SetRelativeLocation(BodyViewOffset + FVector(0.f, -BodyLookDownBackOffset * FMath::SmoothStep(0.f, 1.f, Alpha), 0.f));
}

void AAyWorldCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Headlamp)
	{
		const bool bOn = bHasLamp && HeadlampMode != 0;
		if (Headlamp->IsVisible() != bOn)
		{
			Headlamp->SetVisibility(bOn);
			LampLight->SetVisibility(bOn);
		}
		if (LampViewModel->IsVisible() != bHasLamp)
		{
			LampViewModel->SetVisibility(bHasLamp);
		}
	}
	if (IsMounted())
	{
		UpdateRiding(DeltaSeconds);
		UpdateRidingCamera(DeltaSeconds);
	}
	else
	{
		UpdateMovementSpeed(DeltaSeconds);
		UpdateCameraMotion(DeltaSeconds);
		UpdateBodyView();
	}
	if (bInDialogue)
	{
		UpdateDialogueView(DeltaSeconds);
	}
	UpdateInteraction();
	if (AAyHorse* Owned = OwnedHorse.Get())
	{
		if (CallHorseUntil > 0.f && !IsMounted())
		{
			if (GetWorld()->GetTimeSeconds() > CallHorseUntil || (FVector::Dist2D(Owned->GetActorLocation(), GetActorLocation()) < 450.f && Owned->GetSpeed() < 30.f))
			{
				CallHorseUntil = -1.f;
				Owned->SetDrive(EAyHorseDrive::Idle);
			}
			else
			{
				Owned->SetGoal(GetActorLocation(), Owned->GallopSpeed, 380.f);
			}
		}
	}
	UpdateChewing(DeltaSeconds);
	if (PendingDigTest > 0 && GetWorld()->GetTimeSeconds() > 8.f)
	{
		if (UAyTerrainSubsystem* T = UAyTerrainSubsystem::Get(this))
		{
			bool bRock = false;
			for (int32 i = 0; i < PendingDigTest; ++i)
			{
				const float A = 2.f * PI * i / PendingDigTest;
				const FVector P = GetActorLocation() + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * (500.f + 150.f * (i % 3));
				for (int32 k = 0; k < 6; ++k) { T->Dig(P, FVector(1.f, 0.f, 0.f), 50.f, 35.f, false, bRock); }
				T->Deposit(EAyGround::Sand, P + FVector(0.f, 0.f, 0.f) + FVector(FMath::Sin(A), -FMath::Cos(A), 0.f) * 200.f, 300.f, 30.f);
			}
			UE_LOG(LogAyWorld, Log, TEXT("AyDigTest : %d trous et tas"), PendingDigTest);
		}
		PendingDigTest = 0;
	}
	if (AutoCraftUses > 0 && CraftComponent && !IsSwingingWeapon() && GetWorld()->GetTimeSeconds() >= AutoCraftNext)
	{
		--AutoCraftUses;
		AutoCraftNext = GetWorld()->GetTimeSeconds() + 0.35f;
		DoChop();
	}
	if (InventoryComponent && InventoryComponent->GetActiveItem() != AppliedItem && !IsSwingingWeapon())
	{
		ApplyActiveItem();
	}
}

void AAyWorldCharacter::UpdateMovementSpeed(float DeltaSeconds)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement)
	{
		return;
	}

	const FVector Velocity2D(Movement->Velocity.X, Movement->Velocity.Y, 0.0f);
	const FVector Input = Movement->GetLastInputVector().GetSafeNormal2D();
	const FVector Dir = Input.IsNearlyZero() ? Velocity2D.GetSafeNormal() : Input;

	float DirFactor = 1.0f;
	float ForwardDot = 1.0f;
	if (!Dir.IsNearlyZero())
	{
		ForwardDot = FVector::DotProduct(Dir, GetActorForwardVector());
		DirFactor = ForwardDot >= 0.0f
			? FMath::Lerp(StrafeSpeedFactor, 1.0f, ForwardDot)
			: FMath::Lerp(StrafeSpeedFactor, BackwardSpeedFactor, -ForwardDot);
	}
	const bool bSprintForward = bSprinting && ForwardDot > 0.5f && (!SurvivalComponent || SurvivalComponent->CanSprint());

	float SlopeFactor = 1.0f;
	if (Movement->IsMovingOnGround() && Movement->CurrentFloor.bBlockingHit && !Dir.IsNearlyZero())
	{
		const FVector FloorNormal = Movement->CurrentFloor.HitResult.ImpactNormal;
		const float Grade = -FVector::DotProduct(FloorNormal, Dir) / FMath::Max(FloorNormal.Z, 0.1f);
		const float SlopeDeg = FMath::RadiansToDegrees(FMath::Atan(Grade));
		SlopeFactor = SlopeDeg > 0.0f
			? FMath::GetMappedRangeValueClamped(FVector2D(0.0f, 30.0f), FVector2D(1.0f, UphillSpeedFactor), SlopeDeg)
			: FMath::GetMappedRangeValueClamped(FVector2D(0.0f, -20.0f), FVector2D(1.0f, 1.08f), SlopeDeg);
	}

	SprintAlpha = FMath::FInterpConstantTo(SprintAlpha, bSprintForward ? 1.0f : 0.0f, DeltaSeconds, 1.0f / FMath::Max(SpeedBlendTime, 0.01f));
	const float TargetSpeed = FMath::Lerp(BaseWalkSpeed, BaseSprintSpeed, FMath::SmoothStep(0.0f, 1.0f, SprintAlpha)) * DirFactor * SlopeFactor;
	Movement->MaxWalkSpeed = FMath::FInterpTo(Movement->MaxWalkSpeed, TargetSpeed, DeltaSeconds, 4.0f);

	if (SurvivalComponent)
	{
		SurvivalComponent->SetSprinting(bSprintForward && Movement->IsMovingOnGround() && Velocity2D.Size() > BaseWalkSpeed * 1.05f);
	}
}

void AAyWorldCharacter::UpdateCameraMotion(float DeltaSeconds)
{
	if (!FirstPersonCameraComponent)
	{
		return;
	}
	FirstPersonCameraComponent->ClearAdditiveOffset();

	{
		const float Stiffness = 320.0f;
		const float Damping = 2.0f * 0.75f * FMath::Sqrt(Stiffness);
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(DeltaSeconds / 0.008f), 1, 8);
		for (int32 i = 0; i < Steps; ++i)
		{
			const float H = DeltaSeconds / Steps;
			KickVelocity += (-Stiffness * KickOffset - Damping * KickVelocity) * H;
			KickOffset += KickVelocity * H;
		}
	}
	const FTransform Kick(FRotator(KickOffset.X, 0.0f, KickOffset.Y), FVector(0.0f, 0.0f, -KickOffset.Z));
	if (!bHeadBobEnabled)
	{
		FirstPersonCameraComponent->AddAdditiveOffset(Kick, 0.0f);
		return;
	}

	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	const bool bOnGround = Movement && Movement->IsMovingOnGround();
	const FVector Velocity = GetVelocity();
	const float Speed2D = Velocity.Size2D();

	const float SprintBlend = FMath::Clamp((Speed2D - BaseWalkSpeed) / FMath::Max(BaseSprintSpeed - BaseWalkSpeed, 1.0f), 0.0f, 1.0f);
	const float Stride = FMath::Lerp(WalkStrideLength, SprintStrideLength, SprintBlend);
	if (bOnGround)
	{
		StridePhase = FMath::Fmod(StridePhase + 2.0f * UE_PI * Speed2D * DeltaSeconds / FMath::Max(Stride, 1.0f), 2.0f * UE_PI);
	}
	else
	{
		PeakFallSpeed = FMath::Max(PeakFallSpeed, -Velocity.Z);
	}
	const float TargetWeight = bOnGround ? FMath::Clamp(Speed2D / BaseWalkSpeed, 0.0f, 1.0f) : 0.0f;
	BobWeight = FMath::FInterpTo(BobWeight, TargetWeight, DeltaSeconds, 3.0f);
	const float AmpScale = BobWeight * FMath::Lerp(1.0f, SprintBobScale, SprintBlend);

	const float StepWave = FMath::Cos(2.0f * StridePhase);
	const float SwayWave = FMath::Sin(StridePhase);
	float OffsetZ = -WalkBobAmplitude.X * AmpScale * (0.5f - 0.5f * StepWave);
	const float OffsetY = WalkBobAmplitude.Y * AmpScale * SwayWave;
	float Roll = WalkBobAmplitude.Z * AmpScale * SwayWave;
	const float Pitch = 0.0f;

	BreathTime += DeltaSeconds * FMath::Lerp(1.6f, 2.6f, SprintAlpha);
	OffsetZ += (1.0f - BobWeight) * FMath::Lerp(0.35f, 0.8f, SprintAlpha) * FMath::Sin(BreathTime);

	const float LateralSpeed = FVector::DotProduct(Velocity, GetActorRightVector());
	LeanRoll = FMath::FInterpTo(LeanRoll, StrafeLeanAngle * FMath::Clamp(LateralSpeed / BaseWalkSpeed, -1.0f, 1.0f), DeltaSeconds, 3.0f);
	Roll += LeanRoll;

	const float Stiffness = 250.0f;
	const float Damping = 2.0f * 0.9f * FMath::Sqrt(Stiffness);
	const int32 SubSteps = FMath::Clamp(FMath::CeilToInt(DeltaSeconds / 0.008f), 1, 8);
	const float SubDt = DeltaSeconds / SubSteps;
	for (int32 i = 0; i < SubSteps; ++i)
	{
		LandingVelocity += (-Stiffness * LandingOffset - Damping * LandingVelocity) * SubDt;
		LandingOffset += LandingVelocity * SubDt;
	}
	OffsetZ += LandingOffset;

	const FTransform Offset = Kick * FTransform(FRotator(Pitch, 0.0f, Roll), FVector(0.0f, OffsetY, OffsetZ));
	const float FOVOffset = SprintFOVBoost * FMath::SmoothStep(0.0f, 1.0f, SprintAlpha) * FMath::Clamp(Speed2D / BaseSprintSpeed, 0.0f, 1.0f);
	FirstPersonCameraComponent->AddAdditiveOffset(Offset, FOVOffset);
}

void AAyWorldCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const float FallSpeed = FMath::Max(PeakFallSpeed, -GetVelocity().Z);
	const float Dip = FMath::GetMappedRangeValueClamped(FVector2D(200.0f, 800.0f), FVector2D(2.0f, MaxLandingDip), FallSpeed);
	LandingVelocity -= Dip * 25.0f;
	PeakFallSpeed = 0.0f;
	if (SurvivalComponent && GetWorld()->GetTimeSeconds() > NoFallDamageUntil)
	{
		SurvivalComponent->ApplyFallDamage(FallSpeed);
	}
}

void AAyWorldCharacter::SuppressFallDamage(float Seconds)
{
	NoFallDamageUntil = FMath::Max(NoFallDamageUntil, GetWorld()->GetTimeSeconds() + Seconds);
}

void AAyWorldCharacter::SetHeadBobEnabled(bool bEnabled)
{
	bHeadBobEnabled = bEnabled;
	ApplyCameraAttachment();
}

void AAyWorldCharacter::SetCameraFieldOfView(float NewFOV)
{
	CameraFieldOfView = FMath::Clamp(NewFOV, 60.0f, 120.0f);
	if (FirstPersonCameraComponent)
	{
		FirstPersonCameraComponent->SetFieldOfView(CameraFieldOfView);
	}
}

void AAyWorldCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AAyWorldCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AAyWorldCharacter::DoJumpEnd);

		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AAyWorldCharacter::MoveInput);

		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AAyWorldCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AAyWorldCharacter::LookInput);

		if (SprintInputAction)
		{
			EnhancedInputComponent->BindAction(SprintInputAction, ETriggerEvent::Started, this, &AAyWorldCharacter::DoSprintStart);
			EnhancedInputComponent->BindAction(SprintInputAction, ETriggerEvent::Completed, this, &AAyWorldCharacter::DoSprintEnd);
			EnhancedInputComponent->BindAction(SprintInputAction, ETriggerEvent::Canceled, this, &AAyWorldCharacter::DoSprintEnd);
		}

		if (InteractAction)
		{
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &AAyWorldCharacter::DoInteract);
		}
		if (ChopAction)
		{
			EnhancedInputComponent->BindAction(ChopAction, ETriggerEvent::Triggered, this, &AAyWorldCharacter::DoChop);
		}

		if (!HotbarMappingContext)
		{
			HotbarScrollAction = NewObject<UInputAction>(this, TEXT("IA_HotbarScroll"));
			HotbarScrollAction->ValueType = EInputActionValueType::Axis1D;
			HotbarNextAction = NewObject<UInputAction>(this, TEXT("IA_HotbarNext"));
			HotbarPreviousAction = NewObject<UInputAction>(this, TEXT("IA_HotbarPrevious"));
			HotbarMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Hotbar"));
			HotbarMappingContext->MapKey(HotbarScrollAction, EKeys::MouseWheelAxis);
			HotbarMappingContext->MapKey(HotbarNextAction, EKeys::Gamepad_RightShoulder);
			HotbarMappingContext->MapKey(HotbarPreviousAction, EKeys::Gamepad_LeftShoulder);
		}
		EnhancedInputComponent->BindAction(HotbarScrollAction, ETriggerEvent::Triggered, this, &AAyWorldCharacter::HotbarScrollInput);
		EnhancedInputComponent->BindAction(HotbarNextAction, ETriggerEvent::Started, this, &AAyWorldCharacter::HotbarNext);
		EnhancedInputComponent->BindAction(HotbarPreviousAction, ETriggerEvent::Started, this, &AAyWorldCharacter::HotbarPrevious);
		if (!CallHorseAction)
		{
			CallHorseAction = NewObject<UInputAction>(this, TEXT("IA_CallHorse"));
			HotbarMappingContext->MapKey(CallHorseAction, EKeys::H);
			HotbarMappingContext->MapKey(CallHorseAction, EKeys::Gamepad_DPad_Up);
		}
		EnhancedInputComponent->BindAction(CallHorseAction, ETriggerEvent::Started, this, &AAyWorldCharacter::CallHorse);
		if (!RotatePieceAction)
		{
			RotatePieceAction = NewObject<UInputAction>(this, TEXT("IA_RotatePiece"));
			TiltPieceAction = NewObject<UInputAction>(this, TEXT("IA_TiltPiece"));
			HotbarMappingContext->MapKey(RotatePieceAction, EKeys::R);
			HotbarMappingContext->MapKey(RotatePieceAction, EKeys::Gamepad_DPad_Right);
			HotbarMappingContext->MapKey(TiltPieceAction, EKeys::T);
			HotbarMappingContext->MapKey(TiltPieceAction, EKeys::Gamepad_DPad_Left);
			const FKey SlotKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero };
			for (int32 i = 0; i < UE_ARRAY_COUNT(SlotKeys); ++i)
			{
				UInputAction* A = NewObject<UInputAction>(this, *FString::Printf(TEXT("IA_Slot%d"), i));
				HotbarMappingContext->MapKey(A, SlotKeys[i]);
				SlotActions.Add(A);
			}
		}
		EnhancedInputComponent->BindAction(RotatePieceAction, ETriggerEvent::Started, this, &AAyWorldCharacter::RotatePieceInput);
		EnhancedInputComponent->BindAction(TiltPieceAction, ETriggerEvent::Started, this, &AAyWorldCharacter::TiltPieceInput);
		for (int32 i = 0; i < SlotActions.Num(); ++i)
		{
			EnhancedInputComponent->BindAction(SlotActions[i], ETriggerEvent::Started, this, &AAyWorldCharacter::SelectSlotInput, i);
		}
		if (const APlayerController* PC = GetController<APlayerController>())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
			{
				Subsystem->AddMappingContext(HotbarMappingContext, 1);
			}
		}
	}
	else
	{
		UE_LOG(LogAyWorld, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AAyWorldCharacter::MoveInput(const FInputActionValue& Value)
{
	FVector2D MovementVector = Value.Get<FVector2D>();

	DoMove(MovementVector.X, MovementVector.Y);

}

void AAyWorldCharacter::LookInput(const FInputActionValue& Value)
{
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AAyWorldCharacter::DoAim(float Yaw, float Pitch)
{
	if (bInDialogue)
	{
		return;
	}
	if (GetController())
	{
		AddControllerYawInput(Yaw * LookSensitivity);
		AddControllerPitchInput(Pitch * LookSensitivity);
	}
}

void AAyWorldCharacter::DoMove(float Right, float Forward)
{
	if (bInDialogue)
	{
		return;
	}
	if (IsMounted())
	{
		RideMove = FVector2D(Right, Forward);
		return;
	}
	if (GetController())
	{
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AAyWorldCharacter::DoJumpStart()
{
	if (bInDialogue)
	{
		return;
	}
	if (AAyHorse* Horse = MountedHorse.Get())
	{
		Horse->Jump();
		return;
	}
	Jump();
}

void AAyWorldCharacter::DoJumpEnd()
{
	StopJumping();
}

void AAyWorldCharacter::DoSprintStart()
{
	bSprinting = true;
}

void AAyWorldCharacter::DoSprintEnd()
{
	bSprinting = false;
}

void AAyWorldCharacter::UpdateInteraction()
{
	FocusedPickup.Reset();
	FocusedCarcass.Reset();
	FocusedHorse.Reset();
	FocusedResource.Reset();
	FocusedResourceIndex = INDEX_NONE;
	FocusedWorkbench.Reset();
	FocusedDoor.Reset();
	if (IsMounted() || bInDialogue)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World || !IsLocallyControlled())
	{
		return;
	}
	FVector EyeLoc;
	FRotator EyeRot;
	GetActorEyesViewPoint(EyeLoc, EyeRot);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AyInteract), false, this);
	if (World->SweepSingleByChannel(Hit, EyeLoc, EyeLoc + EyeRot.Vector() * InteractReach, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(6.0f), Query))
	{
		if (AAyAxePickup* Pickup = Cast<AAyAxePickup>(Hit.GetActor()))
		{
			if (Hit.GetComponent() == Pickup->GetAxeMesh() || Hit.Distance < InteractReach * 0.8f)
			{
				FocusedPickup = Pickup;
			}
		}
		else if (AAyCreature* Creature = Cast<AAyCreature>(Hit.GetActor()))
		{
			if (Creature->HasMeat())
			{
				FocusedCarcass = Creature;
			}
		}
		else if (AAyResourceField* Field = Cast<AAyResourceField>(Hit.GetActor()))
		{
			if (Hit.Item != INDEX_NONE && Field->IsAvailable(Hit.Item))
			{
				FocusedResource = Field;
				FocusedResourceIndex = Hit.Item;
			}
		}
		else if (AAyWorkbench* Bench = Cast<AAyWorkbench>(Hit.GetActor()))
		{
			FocusedWorkbench = Bench;
		}
		else if (AAyBuildDoor* Door = Cast<AAyBuildDoor>(Hit.GetActor()))
		{
			FocusedDoor = Door;
		}
		else if (AAyHorse* Horse = Cast<AAyHorse>(Hit.GetActor()))
		{
			if (Horse->bRideable && Horse->GetDrive() != EAyHorseDrive::Player)
			{
				FocusedHorse = Horse;
			}
		}
	}
}

bool AAyWorldCharacter::GetInteractionPrompt(FText& OutAction) const
{
	if (const AAyDisasterDirector* Disasters = AAyDisasterDirector::Get(this))
	{
		switch (Disasters->GetArmed())
		{
		case EAyDisaster::Tornado: OutAction = NSLOCTEXT("AyWorld", "LaunchTornado", "Lancer la tornade (B : annuler)"); return true;
		case EAyDisaster::Meteor: OutAction = NSLOCTEXT("AyWorld", "LaunchMeteor", "Lancer la météorite (B : annuler)"); return true;
		case EAyDisaster::Lightning: OutAction = NSLOCTEXT("AyWorld", "LaunchLightning", "Lancer la foudre (B : annuler)"); return true;
		case EAyDisaster::Tsunami: OutAction = NSLOCTEXT("AyWorld", "LaunchTsunami", "Lancer le tsunami (B : annuler)"); return true;
		default: break;
		}
	}
	if (const AAyAxePickup* Pickup = FocusedPickup.Get())
	{
		if (Pickup->GetAxeMesh()->IsVisible())
		{
			OutAction = Pickup->PromptText;
			return true;
		}
	}
	if (const AAyCreature* Carcass = FocusedCarcass.Get())
	{
		if (Carcass->HasMeat())
		{
			OutAction = Carcass->GetLootPrompt();
			return true;
		}
	}
	if (const AAyResourceField* Field = FocusedResource.Get())
	{
		OutAction = Field->Prompt;
		return true;
	}
	if (const AAyWorkbench* Bench = FocusedWorkbench.Get())
	{
		OutAction = Bench->PromptText;
		return true;
	}
	if (const AAyBuildDoor* Door = FocusedDoor.Get())
	{
		OutAction = Door->IsOpen() ? NSLOCTEXT("AyWorld", "CloseDoor", "Fermer la porte") : NSLOCTEXT("AyWorld", "OpenDoor", "Ouvrir la porte");
		return true;
	}
	if (const AAyHorse* Horse = FocusedHorse.Get())
	{
		OutAction = Horse->DisplayName.IsEmpty()
			? NSLOCTEXT("AyWorld", "MountHorse", "Monter en selle")
			: FText::Format(NSLOCTEXT("AyWorld", "MountHorseNamed", "Monter en selle ({0})"), Horse->DisplayName);
		return true;
	}
	if (IsMounted() || bInDialogue)
	{
		return false;
	}
	if (InventoryComponent && InventoryComponent->GetActiveItem() == UAyInventoryComponent::MeatId && SurvivalComponent && !SurvivalComponent->IsFull(EAyVital::Hunger))
	{
		OutAction = NSLOCTEXT("AyWorld", "EatMeat", "Manger");
		return true;
	}
	if (InventoryComponent && SurvivalComponent)
	{
		const FName Item = InventoryComponent->GetActiveItem();
		if ((Item == TEXT("Mushroom") || Item == TEXT("Berries")) && !SurvivalComponent->IsFull(EAyVital::Hunger))
		{
			OutAction = NSLOCTEXT("AyWorld", "EatFood", "Manger");
			return true;
		}
		if (Item == TEXT("Arnica") && !SurvivalComponent->IsFull(EAyVital::Health))
		{
			OutAction = NSLOCTEXT("AyWorld", "UseHerb", "Se soigner");
			return true;
		}
	}
	if (AxeComponent && AxeComponent->IsEquipped() && AxeComponent->HasTreeInReach())
	{
		OutAction = NSLOCTEXT("AyWorld", "ChopTree", "Abattre l'arbre");
		return true;
	}
	if (CraftComponent && InventoryComponent && CraftComponent->HandlesItem(InventoryComponent->GetActiveItem()))
	{
		FText Hint;
		return CraftComponent->GetPrompt(OutAction, Hint);
	}
	if (InventoryComponent && InventoryComponent->GetActiveItem() == AyItems::Manual)
	{
		OutAction = NSLOCTEXT("AyWorld", "ReadManual", "Lire le manuel");
		return true;
	}
	if (InventoryComponent && InventoryComponent->GetActiveItem() == AyItems::Compass)
	{
		OutAction = NSLOCTEXT("AyWorld", "OpenCompass", "Ouvrir la boussole");
		return true;
	}
	return false;
}

bool AAyWorldCharacter::GetInteractionHint(FText& OutHint) const
{
	FText Action;
	if (IsMounted() || bInDialogue || !CraftComponent || !InventoryComponent || !CraftComponent->HandlesItem(InventoryComponent->GetActiveItem())
		|| FocusedPickup.IsValid() || FocusedCarcass.IsValid() || FocusedResource.IsValid() || FocusedHorse.IsValid()
		|| FocusedWorkbench.IsValid() || FocusedDoor.IsValid())
	{
		return false;
	}
	return CraftComponent->GetPrompt(Action, OutHint);
}

void AAyWorldCharacter::DoInteract()
{
	if (bInDialogue)
	{
		return;
	}
	if (IsMounted())
	{
		Dismount();
		return;
	}
	if (AAyHorse* Horse = FocusedHorse.Get())
	{
		Mount(Horse);
		return;
	}
	if (AAyWorkbench* Bench = FocusedWorkbench.Get())
	{
		if (AAyWorldPlayerController* PC = Cast<AAyWorldPlayerController>(GetController()))
		{
			PC->OpenCraftScreen(Bench);
		}
		return;
	}
	if (AAyBuildDoor* Door = FocusedDoor.Get())
	{
		Door->Toggle();
		return;
	}
	if (AAyResourceField* Field = FocusedResource.Get())
	{
		Field->Harvest(FocusedResourceIndex, this);
		return;
	}
	if (AAyAxePickup* Pickup = FocusedPickup.Get())
	{
		Pickup->PickUp(this);
	}
	else if (AAyCreature* Carcass = FocusedCarcass.Get())
	{
		const int32 Meat = Carcass->TakeMeat();
		if (Meat > 0 && InventoryComponent)
		{
			InventoryComponent->AddItem(UAyInventoryComponent::MeatId, Meat);
			if (LootSound)
			{
				UGameplayStatics::PlaySound2D(this, LootSound, 0.8f);
			}
		}
	}
}

void AAyWorldCharacter::DoChop()
{
	if (bInDialogue)
	{
		return;
	}
	if (AAyDisasterDirector* Disasters = AAyDisasterDirector::Get(this))
	{
		if (Disasters->ConsumeClick())
		{
			return;
		}
	}
	if (IsMounted())
	{
		return;
	}
	if (InventoryComponent && InventoryComponent->GetActiveItem() == AyItems::Compass)
	{
		if (AAyWorldPlayerController* PC = Cast<AAyWorldPlayerController>(GetController()))
		{
			PC->OpenDisasterScreen();
		}
		return;
	}
	if (TryConsumeActiveItem())
	{
		return;
	}
	if (InventoryComponent && InventoryComponent->GetActiveItem() == AyItems::Manual)
	{
		if (AAyWorldPlayerController* PC = Cast<AAyWorldPlayerController>(GetController()))
		{
			PC->OpenManual();
		}
		return;
	}
	if (CraftComponent && InventoryComponent && CraftComponent->HandlesItem(InventoryComponent->GetActiveItem()))
	{
		CraftComponent->Primary();
		return;
	}
	if (InventoryComponent && InventoryComponent->GetActiveItem() == UAyInventoryComponent::MeatId)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		if (SurvivalComponent && !SurvivalComponent->IsFull(EAyVital::Hunger) && Now - LastEatTime > EatCooldown)
		{
			if (MeatComponent && MeatComponent->IsEquipped())
			{
				if (MeatComponent->StartSwing())
				{
					LastEatTime = Now;
				}
			}
			else
			{
				LastEatTime = Now;
				HandleMeatBite();
			}
		}
		return;
	}
	if (AxeComponent && AxeComponent->IsEquipped())
	{
		AxeComponent->StartSwing();
	}
	else if (KnifeComponent && KnifeComponent->IsEquipped())
	{
		KnifeComponent->StartSwing();
	}
}

void AAyWorldCharacter::EquipAxe()
{
	EquipItem(UAyInventoryComponent::AxeId);
}

void AAyWorldCharacter::EquipItem(FName ItemId)
{
	if (!InventoryComponent)
	{
		return;
	}
	if (InventoryComponent->CountItem(ItemId) == 0)
	{
		InventoryComponent->AddItem(ItemId, 1);
	}
	const int32 Slot = InventoryComponent->FindSlot(ItemId);
	if (Slot != INDEX_NONE)
	{
		InventoryComponent->SetActiveSlot(Slot);
	}
	ApplyActiveItem();
}

bool AAyWorldCharacter::IsSwingingWeapon() const
{
	return (AxeComponent && AxeComponent->IsSwinging()) || (KnifeComponent && KnifeComponent->IsSwinging())
		|| (MeatComponent && MeatComponent->IsSwinging()) || (ToolComponent && ToolComponent->IsSwinging());
}

void AAyWorldCharacter::ApplyActiveItem()
{
	if (!AxeComponent || !KnifeComponent || !MeatComponent || !InventoryComponent)
	{
		return;
	}
	const FName Active = IsMounted() ? NAME_None : InventoryComponent->GetActiveItem();
	AppliedItem = InventoryComponent->GetActiveItem();
	if (Active != UAyInventoryComponent::AxeId && AxeComponent->IsEquipped())
	{
		AxeComponent->Unequip();
	}
	if (Active != UAyInventoryComponent::KnifeId && KnifeComponent->IsEquipped())
	{
		KnifeComponent->Unequip();
	}
	if (Active != UAyInventoryComponent::MeatId && MeatComponent->IsEquipped())
	{
		MeatComponent->Unequip();
	}
	const bool bCraft = CraftComponent && ToolComponent && CraftComponent->HandlesItem(Active);
	if (CraftComponent && ToolComponent && (!bCraft || !AxeComponent->IsEquipped() && !KnifeComponent->IsEquipped() && !MeatComponent->IsEquipped()))
	{
		CraftComponent->SetActiveItem(bCraft ? Active : NAME_None, ToolComponent);
	}
	if (!AxeComponent->IsEquipped() && !KnifeComponent->IsEquipped() && !MeatComponent->IsEquipped() && !(ToolComponent && ToolComponent->IsEquipped()))
	{
		if (Active == UAyInventoryComponent::AxeId)
		{
			AxeComponent->Equip();
		}
		else if (Active == UAyInventoryComponent::KnifeId)
		{
			KnifeComponent->Equip();
		}
		else if (Active == UAyInventoryComponent::MeatId)
		{
			MeatComponent->Equip();
		}
	}
	const bool bHandHidden = AxeComponent->IsEquipped() || KnifeComponent->IsEquipped() || MeatComponent->IsEquipped()
		|| (ToolComponent && ToolComponent->IsEquipped() && ToolComponent->bAimForearmAtElbow);
	if (BodyMesh && !AxeHiddenArmBone.IsNone())
	{
		if (bHandHidden && BodyMesh->IsVisible())
		{
			BodyMesh->HideBoneByName(AxeHiddenArmBone, PBO_None);
		}
		else if (!bHandHidden)
		{
			BodyMesh->UnHideBoneByName(AxeHiddenArmBone);
		}
	}
}

bool AAyWorldCharacter::TryConsumeActiveItem()
{
	if (!InventoryComponent || !SurvivalComponent)
	{
		return false;
	}
	const FName Item = InventoryComponent->GetActiveItem();
	float Hunger = 0.f, Health = 0.f;
	if (Item == TEXT("Mushroom")) { Hunger = 14.f; }
	else if (Item == TEXT("Berries")) { Hunger = 6.f; Health = 3.f; }
	else if (Item == TEXT("Arnica")) { Health = 25.f; }
	else { return false; }
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bUseful = (Hunger > 0.f && !SurvivalComponent->IsFull(EAyVital::Hunger)) || (Health > 0.f && !SurvivalComponent->IsFull(EAyVital::Health));
	if (!bUseful || Now - LastEatTime < 0.8f || InventoryComponent->RemoveItem(Item, 1) <= 0)
	{
		return true;
	}
	LastEatTime = Now;
	if (Hunger > 0.f) { SurvivalComponent->Eat(Hunger); }
	if (Health > 0.f) { SurvivalComponent->Heal(Health); }
	if (EatSound)
	{
		UGameplayStatics::PlaySound2D(this, EatSound, 0.8f, FMath::FRandRange(1.0f, 1.15f));
	}
	AddCameraKick(-0.8f, FMath::FRandRange(-0.4f, 0.4f), 0.5f);
	ChewTimeLeft = ChewDuration * 0.6f;
	ChewsDone = 0;
	return true;
}

void AAyWorldCharacter::HandleMeatBite()
{
	if (!SurvivalComponent || !InventoryComponent || SurvivalComponent->IsFull(EAyVital::Hunger)
		|| InventoryComponent->RemoveItem(UAyInventoryComponent::MeatId, 1) <= 0)
	{
		return;
	}
	SurvivalComponent->Eat(MeatHunger);
	if (EatSound)
	{
		UGameplayStatics::PlaySound2D(this, EatSound, 0.9f, FMath::FRandRange(0.95f, 1.05f));
	}
	AddCameraKick(-1.2f, FMath::FRandRange(-0.5f, 0.5f), 0.8f);
	ChewTimeLeft = ChewDuration;
	ChewsDone = 0;
}

void AAyWorldCharacter::UpdateChewing(float DeltaSeconds)
{
	if (ChewTimeLeft <= 0.f || ChewCount <= 0)
	{
		return;
	}
	ChewTimeLeft -= DeltaSeconds;
	const float Elapsed = ChewDuration - ChewTimeLeft;
	const float Interval = ChewDuration / ChewCount;
	if (ChewsDone < ChewCount && Elapsed >= Interval * (ChewsDone + 0.5f))
	{
		const float Fade = 1.f - static_cast<float>(ChewsDone) / ChewCount * 0.6f;
		AddCameraKick(-ChewAmplitude * Fade, FMath::FRandRange(-0.15f, 0.15f), 0.25f * Fade);
		++ChewsDone;
	}
}

void AAyWorldCharacter::HotbarNext()
{
	if (InventoryComponent && !IsSwingingWeapon())
	{
		InventoryComponent->CycleActiveSlot(1);
	}
}

void AAyWorldCharacter::HotbarPrevious()
{
	if (InventoryComponent && !IsSwingingWeapon())
	{
		InventoryComponent->CycleActiveSlot(-1);
	}
}

void AAyWorldCharacter::RotatePieceInput()
{
	if (CraftComponent) { CraftComponent->RotatePiece(); }
}

void AAyWorldCharacter::TiltPieceInput()
{
	if (CraftComponent) { CraftComponent->TiltPiece(); }
}

void AAyWorldCharacter::SelectSlotInput(int32 Slot)
{
	if (InventoryComponent && !IsSwingingWeapon() && !bInDialogue)
	{
		InventoryComponent->SetActiveSlot(Slot);
	}
}

void AAyWorldCharacter::AyCraftKit()
{
	if (!InventoryComponent)
	{
		return;
	}
	for (const FName& Tool : { UAyInventoryComponent::AxeId, AyItems::Shovel, AyItems::Pickaxe, AyItems::Rake, AyItems::Bucket,
		AyItems::Saw, AyItems::Chisel, AyItems::Hammer })
	{
		if (InventoryComponent->CountItem(Tool) == 0) { InventoryComponent->AddItem(Tool, 1); }
	}
	for (const FName& Item : { AyItems::Wood, AyItems::Plank, AyItems::Beam, AyItems::Stone, AyItems::StoneBrick, AyItems::Adobe,
		AyItems::Shingles, AyItems::Soil, AyItems::Sand, AyItems::Gravel, AyItems::Clay, AyItems::Door, AyItems::Window })
	{
		InventoryComponent->AddItem(Item, 20);
	}
}

void AAyWorldCharacter::AySave()
{
	if (CraftComponent) { CraftComponent->SaveCraft(); }
}

void AAyWorldCharacter::AyDigTest(int32 Count)
{
	PendingDigTest = FMath::Clamp(Count, 0, 64);
}

void AAyWorldCharacter::AyCraftReset()
{
	UGameplayStatics::DeleteGameInSlot(TEXT("AyCraft"), 0);
	if (CraftComponent) { CraftComponent->AutosaveInterval = 0.f; }
	UE_LOG(LogAyWorld, Log, TEXT("Sauvegarde de l'artisanat effacée (sauvegarde automatique coupée jusqu'au prochain lancement)"));
}

void AAyWorldCharacter::AyTerrain()
{
	if (const UAyTerrainSubsystem* T = UAyTerrainSubsystem::Get(this))
	{
		float Z = 0.f;
		const bool bCovered = T->GetSurfaceHeight(FVector2D(GetActorLocation()), Z);
		UE_LOG(LogAyWorld, Log, TEXT("AyTerrain : %d tronçons ; sous le joueur : %s z=%.1f sol=%d eau=%.1f"), T->GetChunkCount(),
			bCovered ? TEXT("modifiable") : TEXT("paysage"), Z, (int32)T->GetSurfaceGround(GetActorLocation()), T->GetWaterDepth(GetActorLocation()));
	}
}

void AAyWorldCharacter::AyCraftUse(int32 Times)
{
	AutoCraftUses = FMath::Clamp(Times, 0, 200);
}

void AAyWorldCharacter::AyLook(float Pitch, float Yaw)
{
	if (AController* C = GetController())
	{
		C->SetControlRotation(FRotator(Pitch, Yaw, 0.f));
	}
}

void AAyWorldCharacter::HotbarScrollInput(const FInputActionValue& Value)
{
	const float Delta = Value.Get<float>();
	if (Delta < 0.f) { HotbarNext(); }
	else if (Delta > 0.f) { HotbarPrevious(); }
}

bool AAyWorldCharacter::HasAxe() const
{
	return AxeComponent && AxeComponent->IsEquipped();
}

void AAyWorldCharacter::AddWood(int32 Amount)
{
	if (Amount <= 0 || !InventoryComponent)
	{
		return;
	}
	const int32 Added = InventoryComponent->AddItem(UAyInventoryComponent::WoodId, Amount);
	UE_LOG(LogAyWorld, Log, TEXT("Bois +%d (total %d)"), Added, GetWood());
}

int32 AAyWorldCharacter::GetWood() const
{
	return InventoryComponent ? InventoryComponent->CountItem(UAyInventoryComponent::WoodId) : 0;
}

void AAyWorldCharacter::HandleDeath()
{
	if (IsMounted())
	{
		Dismount();
	}
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->DisableMovement();
	}
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		DisableInput(PC);
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, 1.2f, FLinearColor::Black, false, true);
		}
	}
	GetWorldTimerManager().SetTimer(RespawnTimer, this, &AAyWorldCharacter::Respawn, 2.0f, false);
}

void AAyWorldCharacter::Respawn()
{
	SetActorTransform(SpawnTransform, false, nullptr, ETeleportType::TeleportPhysics);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(MOVE_Walking);
	}
	if (SurvivalComponent)
	{
		SurvivalComponent->ResetVitals();
	}
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetControlRotation(SpawnTransform.Rotator());
		EnableInput(PC);
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 1.5f, FLinearColor::Black, false, false);
		}
	}
}

void AAyWorldCharacter::AyVitals(float Health, float Hunger, float Stamina)
{
	if (SurvivalComponent)
	{
		SurvivalComponent->SetFractions(Health, Hunger, Stamina);
	}
}

void AAyWorldCharacter::AyGive(FName ItemId, int32 Count)
{
	if (InventoryComponent)
	{
		InventoryComponent->AddItem(ItemId, Count);
	}
}

void AAyWorldCharacter::AyWildlife()
{
	if (const AAyWildlifeDirector* Director = AAyWildlifeDirector::Get(GetWorld()))
	{
		Director->DumpState();
	}
}

void AAyWorldCharacter::AyWildlifeEnable(bool bEnable)
{
	if (AAyWildlifeDirector* Director = AAyWildlifeDirector::Get(GetWorld()))
	{
		Director->SetEnabled(bEnable);
	}
}

void AAyWorldCharacter::AddCameraKick(float PitchDeg, float RollDeg, float DropCm)
{
	KickVelocity += FVector(PitchDeg, RollDeg, DropCm) * 22.0f;
}

void AAyWorldCharacter::SetOwnedHorse(AAyHorse* Horse)
{
	OwnedHorse = Horse;
	if (Horse)
	{
		ShowNotice(FText::Format(NSLOCTEXT("AyWorld", "HorseGiven", "{0} est à vous."), Horse->DisplayName), 6.f);
	}
}

void AAyWorldCharacter::Mount(AAyHorse* Horse)
{
	if (!Horse || !Horse->bRideable || IsMounted())
	{
		return;
	}
	MountedHorse = Horse;
	OwnedHorse = Horse;
	CallHorseUntil = -1.f;
	Horse->SetPlayerRider(this);
	AddTickPrerequisiteActor(Horse);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	bUseControllerRotationYaw = false;
	bSprinting = false;
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	MountFrom = GetActorLocation();
	MountAlpha = 0.f;
	RideMove = FVector2D::ZeroVector;
	ApplyActiveItem();
	if (BodyMesh)
	{
		BodyMesh->SetRelativeLocation(BodyViewOffset);
	}
	if (MountSound)
	{
		UGameplayStatics::PlaySound2D(this, MountSound, 0.9f);
	}
	Horse->PlaySnort();
}

void AAyWorldCharacter::Dismount()
{
	AAyHorse* Horse = MountedHorse.Get();
	if (!Horse)
	{
		return;
	}
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Base = Horse->GetActorLocation();
	const FVector Right = Horse->GetActorRightVector();
	FVector Spot = Base - Right * 140.f + FVector(0.f, 0.f, HalfHeight + 5.f);
	const FVector Cands[3] = { Base - Right * 140.f, Base + Right * 140.f, Base - Horse->GetActorForwardVector() * 220.f };
	for (const FVector& Cand : Cands)
	{
		float Z;
		if (AAyWildlifeDirector::GroundHeight(GetWorld(), Cand, Z, nullptr, Horse))
		{
			const FVector Test(Cand.X, Cand.Y, Z + HalfHeight + 5.f);
			FCollisionQueryParams Query(SCENE_QUERY_STAT(AyDismount), false, this);
			Query.AddIgnoredActor(Horse);
			if (!GetWorld()->OverlapBlockingTestByChannel(Test, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34.f, HalfHeight), Query))
			{
				Spot = Test;
				break;
			}
		}
	}
	RemoveTickPrerequisiteActor(Horse);
	Horse->SetPlayerRider(nullptr);
	MountedHorse.Reset();
	SetActorLocationAndRotation(Spot, FRotator(0.f, Horse->GetYaw(), 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->SetMovementMode(MOVE_Walking);
	}
	bUseControllerRotationYaw = true;
	ApplyCameraAttachment();
	if (FirstPersonCameraComponent)
	{
		FPostProcessSettings& PP = FirstPersonCameraComponent->PostProcessSettings;
		PP.bOverride_MotionBlurAmount = false;
		PP.bOverride_MotionBlurMax = false;
		PP.bOverride_VignetteIntensity = false;
		FirstPersonCameraComponent->SetFieldOfView(CameraFieldOfView);
	}
	RideFOV = 0.f;
	RideSpeedAlpha = 0.f;
	if (SpeedLinesMID)
	{
		SpeedLinesMID->SetScalarParameterValue(TEXT("Intensity"), 0.f);
	}
	if (WindAudio && WindAudio->IsPlaying())
	{
		WindAudio->FadeOut(0.6f, 0.f);
	}
	if (MountSound)
	{
		UGameplayStatics::PlaySound2D(this, MountSound, 0.7f, 0.92f);
	}
	ApplyActiveItem();
}

void AAyWorldCharacter::UpdateRiding(float DeltaSeconds)
{
	AAyHorse* Horse = MountedHorse.Get();
	if (!Horse)
	{
		return;
	}
	const bool bAuto = GetWorld()->GetTimeSeconds() < AutoRideUntil;
	Horse->SetRiderInput(bInDialogue ? FVector2D::ZeroVector : (bAuto ? AutoRideMove : RideMove), GetControlRotation().Yaw, bAuto ? bAutoRideSpur : bSprinting);
	RideMove = FVector2D::ZeroVector;
	if (SurvivalComponent)
	{
		SurvivalComponent->SetSprinting(false);
	}

	const FName Hips = SurvivorAnims.PelvisBone;
	USkeletalMeshComponent* Measure = (BodyMesh && BodyMesh->IsVisible()) ? BodyMesh : GetMesh();
	if (Measure->GetSkeletalMeshAsset() && Measure->GetBoneIndex(Hips) != INDEX_NONE)
	{
		const FVector Measured = GetActorTransform().InverseTransformPosition(Measure->GetSocketLocation(Hips));
		RideHipsOffset = MountAlpha < 1.f ? Measured : FMath::Lerp(RideHipsOffset, Measured, 0.2f);
	}
	const FTransform Seat = Horse->GetSeatTransform();
	const FQuat Rot = Seat.GetRotation();
	FVector Target = Seat.GetLocation() + Rot.RotateVector(RideSeatAdjust) - Rot.RotateVector(RideHipsOffset);
	if (MountAlpha < 1.f)
	{
		MountAlpha = FMath::Min(MountAlpha + DeltaSeconds / 0.55f, 1.f);
		const float A = FMath::SmoothStep(0.f, 1.f, MountAlpha);
		Target = FMath::Lerp(MountFrom, Target, A) + FVector(0.f, 0.f, 45.f * FMath::Sin(UE_PI * A));
	}
	SetActorLocationAndRotation(Target, Rot, false, nullptr, ETeleportType::TeleportPhysics);

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		FRotator Ctrl = PC->GetControlRotation();
		const float Rel = FMath::FindDeltaAngleDegrees(Horse->GetYaw(), Ctrl.Yaw);
		if (FMath::Abs(Rel) > RideLookLimit)
		{
			Ctrl.Yaw = Horse->GetYaw() + FMath::Sign(Rel) * RideLookLimit;
			PC->SetControlRotation(Ctrl);
		}
	}
}

void AAyWorldCharacter::UpdateRidingCamera(float DeltaSeconds)
{
	AAyHorse* Horse = MountedHorse.Get();
	if (!Horse || !FirstPersonCameraComponent)
	{
		return;
	}
	FirstPersonCameraComponent->ClearAdditiveOffset();

	const FTransform Seat = Horse->GetSeatTransform();
	const FVector Eye = Seat.GetLocation() + Seat.GetRotation().RotateVector(FVector(RideEyeForward, 0.f, RideEyeAboveSeat));
	const FVector Rel = GetCapsuleComponent()->GetComponentTransform().InverseTransformPosition(Eye);
	FirstPersonCameraComponent->SetRelativeLocation(MountAlpha < 1.f ? FMath::Lerp(FirstPersonCameraComponent->GetRelativeLocation(), Rel, MountAlpha) : Rel);

	{
		const float Stiffness = 320.0f;
		const float Damping = 2.0f * 0.75f * FMath::Sqrt(Stiffness);
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(DeltaSeconds / 0.008f), 1, 8);
		for (int32 i = 0; i < Steps; ++i)
		{
			const float H = DeltaSeconds / Steps;
			KickVelocity += (-Stiffness * KickOffset - Damping * KickVelocity) * H;
			KickOffset += KickVelocity * H;
		}
	}
	const float Impact = Horse->GetImpact();
	if (Impact > LastRideImpact + 0.3f)
	{
		AddCameraKick(-2.2f * Impact, FMath::FRandRange(-1.f, 1.f) * Impact, 6.f * Impact);
	}
	LastRideImpact = Impact;

	const float Speed = FMath::Max(Horse->GetSpeed(), 0.f);
	const float Canter = FMath::Clamp(Speed / FMath::Max(Horse->GallopSpeed, 1.f), 0.f, 1.f);
	const float Full = Horse->GetFullGallopAlpha();
	RideSpeedAlpha = FMath::FInterpTo(RideSpeedAlpha, Full, DeltaSeconds, 2.5f);

	const float Phase = Horse->GetGaitPhase() * 2.f * UE_PI;
	const float Pitch = bHeadBobEnabled ? -(0.35f + 0.55f * RideSpeedAlpha) * Canter * FMath::Sin(Phase) : 0.f;
	const float Sway = bHeadBobEnabled ? 0.3f * Canter * FMath::Sin(Phase + 1.3f) : 0.f;
	const float LeanGoal = FMath::Clamp(Horse->GetTurnRateNow() * 0.07f * Canter, -7.f, 7.f);
	RideRoll = FMath::FInterpTo(RideRoll, LeanGoal, DeltaSeconds, 4.f);
	RideShakeTime += DeltaSeconds * (6.f + 16.f * RideSpeedAlpha);
	const float Shake = bHeadBobEnabled ? FMath::Square(RideSpeedAlpha) * 0.35f : 0.f;
	const float ShakeP = Shake * FMath::PerlinNoise1D(RideShakeTime);
	const float ShakeR = Shake * FMath::PerlinNoise1D(RideShakeTime + 37.f);

	const FTransform Kick(FRotator(KickOffset.X, 0.0f, KickOffset.Y), FVector(0.0f, 0.0f, -KickOffset.Z));
	const FTransform Offset = Kick * FTransform(FRotator(Pitch + ShakeP, 0.f, RideRoll + Sway + ShakeR), FVector::ZeroVector);
	RideFOV = FMath::FInterpTo(RideFOV, RideFOVBoost * (0.25f * Canter + 0.75f * FMath::Pow(RideSpeedAlpha, 1.3f)), DeltaSeconds, 2.f);
	FirstPersonCameraComponent->AddAdditiveOffset(Offset, RideFOV);

	FPostProcessSettings& PP = FirstPersonCameraComponent->PostProcessSettings;
	PP.bOverride_MotionBlurAmount = true;
	PP.MotionBlurAmount = FMath::Lerp(0.4f, 1.f, RideSpeedAlpha);
	PP.bOverride_MotionBlurMax = true;
	PP.MotionBlurMax = FMath::Lerp(5.f, 12.f, RideSpeedAlpha);
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = FMath::Lerp(0.4f, 0.8f, RideSpeedAlpha);
	FirstPersonCameraComponent->PostProcessBlendWeight = 1.f;
	if (!SpeedLinesMID)
	{
		if (UMaterialInterface* Mat = SpeedLinesMaterial.LoadSynchronous())
		{
			SpeedLinesMID = UMaterialInstanceDynamic::Create(Mat, this);
			PP.AddBlendable(SpeedLinesMID, 1.f);
		}
	}
	if (SpeedLinesMID)
	{
		SpeedLinesMID->SetScalarParameterValue(TEXT("Intensity"), FMath::Pow(RideSpeedAlpha, 1.5f));
	}

	if (WindAudio && WindAudio->GetSound())
	{
		const float Vol = FMath::SmoothStep(500.f, Horse->FullGallopSpeed, Speed);
		if (Vol > 0.02f)
		{
			if (!WindAudio->IsPlaying())
			{
				WindAudio->Play(FMath::FRandRange(0.f, 4.f));
			}
			WindAudio->SetVolumeMultiplier(Vol * 1.1f);
			WindAudio->SetPitchMultiplier(0.85f + 0.4f * RideSpeedAlpha);
		}
		else if (WindAudio->IsPlaying())
		{
			WindAudio->Stop();
		}
	}
}

void AAyWorldCharacter::CallHorse()
{
	AAyHorse* Horse = OwnedHorse.Get();
	if (!Horse || IsMounted() || bInDialogue)
	{
		return;
	}
	if (WhistleSound)
	{
		UGameplayStatics::PlaySound2D(this, WhistleSound, 0.8f);
	}
	if (FVector::Dist2D(Horse->GetActorLocation(), GetActorLocation()) > 30000.f)
	{
		const FVector Back = GetActorLocation() - GetActorForwardVector() * 6000.f;
		float Z;
		if (AAyWildlifeDirector::GroundHeight(GetWorld(), Back, Z, nullptr, Horse))
		{
			Horse->SetActorLocation(FVector(Back.X, Back.Y, Z));
		}
	}
	Horse->PlayWhinny();
	Horse->SetGoal(GetActorLocation(), Horse->GallopSpeed, 380.f);
	CallHorseUntil = GetWorld()->GetTimeSeconds() + 60.f;
}

void AAyWorldCharacter::NotifyTreeFelled()
{
	if (bRiderEventDone || !RiderEventClass)
	{
		return;
	}
	bRiderEventDone = true;
	GetWorldTimerManager().SetTimer(RiderEventTimer, this, &AAyWorldCharacter::LaunchRiderEvent, FMath::Max(RiderEventDelay, 0.1f), false);
}

void AAyWorldCharacter::LaunchRiderEvent()
{
	if (IsMounted())
	{
		Dismount();
	}
	AAyRiderNPC::LaunchEvent(GetWorld(), RiderEventClass, this);
}

void AAyWorldCharacter::AyRider()
{
	bRiderEventDone = true;
	LaunchRiderEvent();
}

void AAyWorldCharacter::AyHorseHere()
{
	if (!RiderEventClass)
	{
		return;
	}
	const AAyRiderNPC* CDO = RiderEventClass->GetDefaultObject<AAyRiderNPC>();
	if (!CDO->GiftHorseClass)
	{
		return;
	}
	const FVector At = GetActorLocation() + GetActorForwardVector() * 400.f;
	float Z = At.Z;
	AAyWildlifeDirector::GroundHeight(GetWorld(), At, Z);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AAyHorse* Horse = GetWorld()->SpawnActor<AAyHorse>(CDO->GiftHorseClass, FVector(At.X, At.Y, Z), FRotator(0.f, GetActorRotation().Yaw + 90.f, 0.f), Params))
	{
		Horse->bRideable = true;
		SetOwnedHorse(Horse);
	}
}

void AAyWorldCharacter::AyTeleport(float XMeters, float YMeters)
{
	const FVector At(XMeters * 100.f, YMeters * 100.f, 0.f);
	float Z;
	if (!AAyWildlifeDirector::LandscapeHeight(GetWorld(), At, Z))
	{
		return;
	}
	if (AAyHorse* Horse = MountedHorse.Get())
	{
		Horse->SetActorLocation(FVector(At.X, At.Y, Z));
		return;
	}
	SetActorLocation(FVector(At.X, At.Y, Z + 120.f), false, nullptr, ETeleportType::TeleportPhysics);
}

bool AAyWorldCharacter::TravelTo(FVector2D Center, float Radius)
{
	UWorld* World = GetWorld();
	const AAyWildlifeDirector* Director = AAyWildlifeDirector::Get(World);
	FVector Spot = FVector::ZeroVector;
	float SpotYaw = 0.f;
	bool bFound = false;
	const float MaxR = FMath::Max(Radius, 8000.f);
	for (int32 i = 0; i < 900 && !bFound; ++i)
	{
		const float R = MaxR * FMath::Sqrt(i / 900.f);
		const float A = i * 2.39996f;
		const FVector At(Center.X + R * FMath::Cos(A), Center.Y + R * FMath::Sin(A), 0.f);
		float Z;
		FVector N;
		if (!AAyWildlifeDirector::LandscapeHeight(World, At, Z, &N) || N.Z < FMath::Cos(FMath::DegreesToRadians(22.f)))
		{
			continue;
		}
		if (Director && Director->QueryWater(FVector(At.X, At.Y, Z), 600.f).bInWater)
		{
			continue;
		}
		Spot = FVector(At.X, At.Y, Z);
		SpotYaw = R > 100.f ? FMath::RadiansToDegrees(FMath::Atan2(Center.Y - At.Y, Center.X - At.X)) : 0.f;
		bFound = true;
	}
	if (!bFound)
	{
		return false;
	}
	PlaceAfterTravel(Spot, SpotYaw);
	return true;
}

bool AAyWorldCharacter::TravelToPoint(FVector Point, float Yaw)
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AyTravel), true, this);
	FVector Spot = Point;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0.f, 0.f, 300.f), Point - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params))
	{
		Spot = Hit.ImpactPoint;
	}
	PlaceAfterTravel(Spot, Yaw);
	return true;
}

float AAyWorldCharacter::SecondsSinceTravel() const
{
	return GetWorld() ? GetWorld()->GetTimeSeconds() - LastTravelTime : 1000.f;
}

void AAyWorldCharacter::PlaceAfterTravel(const FVector& Spot, float SpotYaw)
{
	LastTravelTime = GetWorld()->GetTimeSeconds();
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetControlRotation(FRotator(0.f, SpotYaw, 0.f));
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 1.6f, FLinearColor::Black, false, false);
		}
	}
	AAyHorse* Horse = MountedHorse.IsValid() ? MountedHorse.Get() : OwnedHorse.Get();
	if (Horse)
	{
		const bool bWasMounted = IsMounted();
		Horse->SetActorLocationAndRotation(Spot, FRotator(0.f, SpotYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		if (!bWasMounted)
		{
			SetActorLocation(Spot - Horse->GetActorRightVector() * 140.f + FVector(0.f, 0.f, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
			Mount(Horse);
		}
		return;
	}
	SetActorLocationAndRotation(Spot + FVector(0.f, 0.f, 120.f), FRotator(0.f, SpotYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
}

void AAyWorldCharacter::BeginDialogue(AActor* Speaker, UUserWidget* Widget)
{
	bInDialogue = true;
	DialogueSpeaker = Speaker;
	bSprinting = false;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
	}
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		FInputModeGameAndUI Mode;
		if (Widget)
		{
			Mode.SetWidgetToFocus(Widget->TakeWidget());
		}
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
		if (AAyWorldPlayerController* AyPC = Cast<AAyWorldPlayerController>(PC))
		{
			AyPC->SetHUDHidden(true);
		}
	}
}

void AAyWorldCharacter::EndDialogue()
{
	bInDialogue = false;
	DialogueSpeaker.Reset();
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
		if (AAyWorldPlayerController* AyPC = Cast<AAyWorldPlayerController>(PC))
		{
			AyPC->SetHUDHidden(false);
		}
	}
}

void AAyWorldCharacter::UpdateDialogueView(float DeltaSeconds)
{
	const AActor* Speaker = DialogueSpeaker.Get();
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!Speaker || !PC)
	{
		return;
	}
	FVector Target = Speaker->GetActorLocation() + FVector(0.f, 0.f, 60.f);
	if (const AAyRiderNPC* Rider = Cast<AAyRiderNPC>(Speaker))
	{
		Target = Rider->GetHeadLocation() - FVector(0.f, 0.f, 25.f);
	}
	FVector EyeLoc;
	FRotator EyeRot;
	GetActorEyesViewPoint(EyeLoc, EyeRot);
	const FRotator Want = (Target - EyeLoc).Rotation();
	PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), FRotator(Want.Pitch, Want.Yaw, 0.f), DeltaSeconds, 2.5f));
}

void AAyWorldCharacter::ShowNotice(const FText& Text, float Duration)
{
	NoticeText = Text;
	NoticeStart = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	NoticeDuration = Duration;
}

bool AAyWorldCharacter::GetNotice(FText& OutText, float& OutAlpha) const
{
	const float Age = GetWorld() ? GetWorld()->GetTimeSeconds() - NoticeStart : 1e9f;
	if (Age < 0.f || Age > NoticeDuration || NoticeText.IsEmpty())
	{
		return false;
	}
	OutText = NoticeText;
	OutAlpha = FMath::Clamp(Age / 0.4f, 0.f, 1.f) * FMath::Clamp((NoticeDuration - Age) / 0.8f, 0.f, 1.f);
	return true;
}

void AAyWorldCharacter::AyMount()
{
	if (AAyHorse* Horse = OwnedHorse.Get())
	{
		if (FVector::Dist(Horse->GetActorLocation(), GetActorLocation()) < 2000.f)
		{
			Mount(Horse);
		}
	}
}

void AAyWorldCharacter::AyAutoRide(float Forward, float Right, bool bSpur, float Seconds)
{
	AutoRideMove = FVector2D(Right, Forward);
	bAutoRideSpur = bSpur;
	AutoRideUntil = GetWorld()->GetTimeSeconds() + Seconds;
}

void AAyWorldCharacter::AyDialogueChoose(int32 Index)
{
	for (TActorIterator<AAyRiderNPC> It(GetWorld()); It; ++It)
	{
		It->HandleChoice(Index);
	}
	for (TActorIterator<AAyVillager> It(GetWorld()); It; ++It)
	{
		It->HandleChoice(Index);
	}
}

void AAyWorldCharacter::AyDialogueNext()
{
	for (TActorIterator<AAyRiderNPC> It(GetWorld()); It; ++It)
	{
		It->HandleAdvance();
	}
	for (TActorIterator<AAyVillager> It(GetWorld()); It; ++It)
	{
		It->HandleAdvance();
	}
}

void AAyWorldCharacter::AyHeadlamp(int32 Mode)
{
	HeadlampMode = FMath::Clamp(Mode, 0, 2);
}

void AAyWorldCharacter::GiveLamp()
{
	bHasLamp = true;
	HeadlampMode = 1;
}

void AAyWorldCharacter::AyLamp(int32 Mode)
{
	if (Mode == 2)
	{
		GiveLamp();
		return;
	}
	HeadlampMode = Mode != 0 ? 1 : 0;
}
