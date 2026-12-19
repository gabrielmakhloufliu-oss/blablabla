#include "Riding/AyHorse.h"
#include "Riding/AyObstacleGrid.h"
#include "Wildlife/AyCreatureSpecies.h"
#include "Wildlife/AyWildlifeDirector.h"
#include "AyWorldCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Landscape.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	const TCHAR* HorseFootBone[4] = { TEXT("fl_end"), TEXT("fr_end"), TEXT("hl_end"), TEXT("hr_end") };

	float HorseFrac(float X) { return X - FMath::FloorToFloat(X); }

	bool IsSoftObstacle(const FHitResult& Hit)
	{
		const AActor* A = Hit.GetActor();
		if (!A || Cast<ALandscapeProxy>(A) || A->GetClass()->GetName().Contains(TEXT("Water")))
		{
			return true;
		}
		if (Cast<APawn>(A) || A->IsA<AAyHorse>())
		{
			return true;
		}
		const UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(Hit.GetComponent());
		if (!SMC || !SMC->GetStaticMesh())
		{
			return true;
		}
		{
			const FString N = SMC->GetStaticMesh()->GetName();
			static const TCHAR* Soft[] = { TEXT("Plant"), TEXT("Grass"), TEXT("Fern"), TEXT("Bush"), TEXT("Shrub"), TEXT("Flower"), TEXT("Litter"), TEXT("Moss") };
			for (const TCHAR* S : Soft)
			{
				if (N.Contains(S))
				{
					return true;
				}
			}
		}
		return false;
	}
}

AAyHorse::AAyHorse()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	BodyCapsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("BodyCapsule"));
	BodyCapsule->SetupAttachment(Root);
	BodyCapsule->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
	BodyCapsule->SetCapsuleSize(38.f, 125.f);
	BodyCapsule->SetRelativeLocation(FVector(0.f, 0.f, 125.f));
	BodyCapsule->SetCollisionObjectType(ECC_WorldDynamic);
	BodyCapsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	BodyCapsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	BodyCapsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	BodyCapsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BodyCapsule->SetCanEverAffectNavigation(false);
	BodyCapsule->SetGenerateOverlapEvents(false);

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	auto MakeLoop = [this](const TCHAR* Name)
	{
		UAudioComponent* A = CreateDefaultSubobject<UAudioComponent>(Name);
		A->SetupAttachment(Root);
		A->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
		A->bAutoActivate = false;
		return A;
	};
	HoofWalk = MakeLoop(TEXT("HoofWalk"));
	HoofTrot = MakeLoop(TEXT("HoofTrot"));
	HoofGallop = MakeLoop(TEXT("HoofGallop"));
	Splash = MakeLoop(TEXT("Splash"));

	for (FVector& F : FootLocal)
	{
		F = FVector::ZeroVector;
	}
}

void AAyHorse::BeginPlay()
{
	Super::BeginPlay();
	Yaw = GetActorRotation().Yaw;
	GroundZ = GetActorLocation().Z;
	bHasGround = true;
	ApplySpecies();

	Attenuation = NewObject<USoundAttenuation>(this);
	Attenuation->Attenuation.bAttenuate = true;
	Attenuation->Attenuation.bSpatialize = true;
	Attenuation->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	Attenuation->Attenuation.AttenuationShapeExtents = FVector(400.f);
	Attenuation->Attenuation.FalloffDistance = 15000.f;
	for (UAudioComponent* A : { HoofWalk.Get(), HoofTrot.Get(), HoofGallop.Get(), Splash.Get() })
	{
		A->AttenuationSettings = Attenuation;
		A->bAllowSpatialization = true;
	}
	HoofWalk->SetSound(WalkLoop);
	HoofTrot->SetSound(TrotLoop);
	HoofGallop->SetSound(GallopLoop);
	Splash->SetSound(SplashLoop);

	FBox Land(ForceInit);
	for (TActorIterator<ALandscapeProxy> It(GetWorld()); It; ++It)
	{
		Land += It->GetComponentsBoundingBox(true, true);
	}
	if (Land.IsValid && Land.GetSize().X > 10000.f)
	{
		WorldMin = FVector2D(Land.Min.X + 1500.f, Land.Min.Y + 1500.f);
		WorldMax = FVector2D(Land.Max.X - 1500.f, Land.Max.Y - 1500.f);
	}
	Pose.Seed = FMath::FRand();
}

void AAyHorse::ApplySpecies()
{
	if (!Species || !Species->Mesh)
	{
		return;
	}
	Mesh->SetSkeletalMesh(Species->Mesh);
	Mesh->SetAnimInstanceClass(UAyCreatureAnimInstance::StaticClass());
	AnimInstance = Cast<UAyCreatureAnimInstance>(Mesh->GetAnimInstance());
	Mesh->SetCastShadow(true);
	BodyCapsule->SetCapsuleSize(Species->BodyRadius, Species->BodyHalfLength + Species->BodyRadius);
	BodyCapsule->SetRelativeLocation(FVector(0.f, 0.f, Species->BodyCenterHeight));

	const FReferenceSkeleton& Ref = Species->Mesh->GetRefSkeleton();
	TArray<FTransform> CS;
	CS.SetNum(Ref.GetNum());
	for (int32 i = 0; i < Ref.GetNum(); ++i)
	{
		const int32 P = Ref.GetParentIndex(i);
		CS[i] = P >= 0 ? Ref.GetRefBonePose()[i] * CS[P] : Ref.GetRefBonePose()[i];
	}
	bFeetValid = true;
	for (int32 k = 0; k < 4; ++k)
	{
		const int32 B = Ref.FindBoneIndex(FName(HorseFootBone[k]));
		bFeetValid &= B != INDEX_NONE;
		FootLocal[k] = B != INDEX_NONE ? CS[B].GetLocation() : FVector::ZeroVector;
	}
	const int32 SeatIndex = Ref.FindBoneIndex(SeatBone);
	if (SeatIndex != INDEX_NONE)
	{
		SeatLocal = FTransform(CS[SeatIndex].GetLocation());
		bSeatValid = true;
	}
	Pose.Body = EAyCreatureBody::Quadruped;
	Pose.Species = Species;
}

void AAyHorse::SetRiderInput(const FVector2D& Move, float CameraYaw, bool bInSpur)
{
	RiderMove = Move;
	RiderCameraYaw = CameraYaw;
	bSpur = bInSpur;
}

void AAyHorse::Jump()
{
	bJumpQueued = true;
}

void AAyHorse::SetGoal(const FVector& InGoal, float InMaxSpeed, float InStopDistance)
{
	Goal = InGoal;
	GoalMaxSpeed = InMaxSpeed;
	GoalStop = InStopDistance;
	Drive = EAyHorseDrive::Goal;
}

void AAyHorse::SetLeader(AActor* InLeader, float InRopeLength)
{
	Leader = InLeader;
	RopeLength = InRopeLength;
	Drive = InLeader ? EAyHorseDrive::Led : EAyHorseDrive::Idle;
}

void AAyHorse::SetDrive(EAyHorseDrive InDrive)
{
	Drive = InDrive;
	if (Drive != EAyHorseDrive::Player)
	{
		RiderMove = FVector2D::ZeroVector;
		bSpur = false;
	}
}

void AAyHorse::SetPlayerRider(AAyWorldCharacter* InRider)
{
	PlayerRider = InRider;
	SetDrive(InRider ? EAyHorseDrive::Player : EAyHorseDrive::Idle);
	BodyCapsule->SetCollisionResponseToChannel(ECC_Pawn, InRider ? ECR_Ignore : ECR_Block);
	Mesh->bEnableUpdateRateOptimizations = InRider == nullptr;
}

FTransform AAyHorse::GetSeatTransform() const
{
	FTransform Local = SeatLocal;
	if (Mesh->GetSkeletalMeshAsset() && Mesh->GetBoneIndex(SeatBone) != INDEX_NONE)
	{
		Local = Mesh->GetSocketTransform(SeatBone, RTS_Component);
	}
	const FTransform& MeshXf = Mesh->GetComponentTransform();
	const FVector Loc = MeshXf.TransformPosition(Local.GetLocation() + SeatOffset);
	return FTransform(FRotator(0.f, Yaw, 0.f), Loc);
}

FVector AAyHorse::GetHeadLocation() const
{
	if (Mesh->GetSkeletalMeshAsset() && Mesh->GetBoneIndex(HeadBone) != INDEX_NONE)
	{
		return Mesh->GetSocketLocation(HeadBone);
	}
	return GetActorLocation() + GetActorForwardVector() * 150.f + FVector(0.f, 0.f, 180.f);
}

float AAyHorse::GetFullGallopAlpha() const
{
	return FMath::Clamp((Speed - GallopSpeed * 0.75f) / FMath::Max(FullGallopSpeed - GallopSpeed * 0.75f, 1.f), 0.f, 1.f);
}

void AAyHorse::PlayWhinny()
{
	PlayOneShot(WhinnySound, 1.f);
}

void AAyHorse::PlaySnort()
{
	PlayOneShot(SnortSound, 0.8f);
}

void AAyHorse::PlayOneShot(USoundBase* Sound, float Volume)
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetHeadLocation(), Volume, FMath::FRandRange(0.95f, 1.05f), 0.f, Attenuation);
	}
}

bool AAyHorse::Ground(const FVector& At, float& OutZ, FVector* OutNormal) const
{
	bool bOk = AAyWildlifeDirector::GroundHeight(GetWorld(), At, OutZ, OutNormal, this);
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AyHorseFloor), true, this);
	if (const AAyWorldCharacter* R = PlayerRider.Get())
	{
		Query.AddIgnoredActor(R);
	}
	FHitResult Hit;
	const FVector Start(At.X, At.Y, At.Z + 250.f);
	const FVector End(At.X, At.Y, At.Z - 600.f);
	for (int32 Try = 0; Try < 16 && GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, Objects, Query); ++Try)
	{
		const UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(Hit.GetComponent());
		const FString FloorMesh = (SMC && SMC->GetStaticMesh()) ? SMC->GetStaticMesh()->GetName() : FString();
		if (FloorMesh.StartsWith(TEXT("SM_Cave")) || FloorMesh.StartsWith(TEXT("SM_Camp")))
		{
			if (!bOk || Hit.ImpactPoint.Z > OutZ - 30.f)
			{
				OutZ = Hit.ImpactPoint.Z;
				if (OutNormal)
				{
					*OutNormal = Hit.ImpactNormal;
				}
				bOk = true;
			}
			break;
		}
		Query.AddIgnoredComponent(Hit.GetComponent());
	}
	static const FBox CaveZone(FVector(100200.f, 198400.f, 4400.f), FVector(130200.f, 273700.f, 25000.f));
	if (CaveZone.IsInside(FVector(At.X, At.Y, FMath::Max(At.Z, 4500.f))) && bOk && OutZ < At.Z - 400.f)
	{
		return false;
	}
	return bOk;
}

float AAyHorse::WaterDepthAt(const FVector& At, float AtGroundZ) const
{
	if (const AAyWildlifeDirector* Dir = AAyWildlifeDirector::Get(GetWorld()))
	{
		const FAyWaterInfo W = Dir->QueryWater(At, 0.f);
		if (W.bInWater)
		{
			return FMath::Max(W.SurfaceZ - AtGroundZ, 0.f);
		}
	}
	return 0.f;
}

bool AAyHorse::Probe(const FVector& From, const FVector& Dir, float Distance, FVector* OutBlockNormal) const
{
	const FVector Target = From + Dir * Distance;
	if (Target.X < WorldMin.X || Target.Y < WorldMin.Y || Target.X > WorldMax.X || Target.Y > WorldMax.Y)
	{
		LastBlock = FString::Printf(TEXT("limites %s..%s"), *WorldMin.ToString(), *WorldMax.ToString());
		if (OutBlockNormal)
		{
			*OutBlockNormal = -Dir;
		}
		return false;
	}
	float Z;
	FVector N;
	if (!Ground(Target, Z, &N))
	{
		LastBlock = TEXT("sol absent");
		return false;
	}
	const float SlopeDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(N.Z, -1.f, 1.f)));
	const float Rise = Z - GroundZ;
	const float Grade = FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(Rise), Distance));
	if (Grade > MaxSlope + 4.f || (SlopeDeg > MaxSlope + 12.f && Rise > 40.f))
	{
		LastBlock = FString::Printf(TEXT("pente %.0f / %.0f"), SlopeDeg, Grade);
		if (OutBlockNormal)
		{
			*OutBlockNormal = FVector(N.X, N.Y, 0.f).GetSafeNormal();
		}
		return false;
	}
	if (WaterDepthAt(Target, Z) > MaxWadeDepth)
	{
		LastBlock = FString::Printf(TEXT("eau %.0f cm"), WaterDepthAt(Target, Z));
		if (OutBlockNormal)
		{
			*OutBlockNormal = -Dir;
		}
		return false;
	}
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AyHorseProbe), false, this);
	if (const AAyWorldCharacter* R = PlayerRider.Get())
	{
		Query.AddIgnoredActor(R);
	}
	TArray<FHitResult> Hits;
	const float H = 120.f;
	GetWorld()->SweepMultiByObjectType(Hits, From + FVector(0.f, 0.f, H), Target + FVector(0.f, 0.f, H + Rise), FQuat::Identity, Objects, FCollisionShape::MakeSphere(32.f), Query);
	for (const FHitResult& Hit : Hits)
	{
		if (Hit.bBlockingHit && !IsSoftObstacle(Hit))
		{
			const UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(Hit.GetComponent());
			LastBlock = FString::Printf(TEXT("obstacle %s / %s"), *GetNameSafe(Hit.GetActor()), SMC && SMC->GetStaticMesh() ? *SMC->GetStaticMesh()->GetName() : *GetNameSafe(Hit.GetComponent()));
			if (OutBlockNormal)
			{
				*OutBlockNormal = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.f).GetSafeNormal();
			}
			return false;
		}
	}
	if (const UAyObstacleGrid* Trees = UAyObstacleGrid::Get(GetWorld()))
	{
		FVector N2;
		if (Trees->SweepBlocked(From, Target, 45.f, &N2))
		{
			LastBlock = TEXT("tronc");
			if (OutBlockNormal)
			{
				*OutBlockNormal = N2;
			}
			return false;
		}
	}
	return true;
}

void AAyHorse::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Species || !Species->Mesh)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	Impact = FMath::FInterpTo(Impact, 0.f, Dt, 5.f);
	RearTime -= Dt;

	float WantYaw = Yaw;
	float WantSpeed = 0.f;
	switch (Drive)
	{
	case EAyHorseDrive::Player: ThinkPlayer(Dt, WantYaw, WantSpeed); break;
	case EAyHorseDrive::Goal: ThinkGoal(Dt, WantYaw, WantSpeed); break;
	case EAyHorseDrive::Led: ThinkLed(Dt, WantYaw, WantSpeed); break;
	default: ThinkIdle(Dt, WantYaw, WantSpeed); break;
	}
	if (RearTime > 0.f)
	{
		WantSpeed = 0.f;
	}
	Move(Dt, WantYaw, WantSpeed);
	UpdateFeet(Dt);
	UpdatePose(Dt);
	UpdateAudio(Dt);
}

void AAyHorse::ThinkPlayer(float Dt, float& OutYaw, float& OutSpeed)
{
	const float Amount = FMath::Clamp(RiderMove.Size(), 0.f, 1.f);
	if (Amount < 0.2f)
	{
		SpurTime = 0.f;
		OutSpeed = 0.f;
		OutYaw = Yaw;
		return;
	}
	if (RiderMove.Y < -0.5f && FMath::Abs(RiderMove.X) < 0.5f)
	{
		SpurTime = 0.f;
		OutYaw = Yaw;
		OutSpeed = -WalkSpeed * 0.8f;
		return;
	}
	OutYaw = FRotator::NormalizeAxis(RiderCameraYaw + FMath::RadiansToDegrees(FMath::Atan2(RiderMove.X, FMath::Max(RiderMove.Y, 0.f))));
	SpurTime = bSpur ? SpurTime + Dt : 0.f;
	if (bSpur)
	{
		const float Build = FMath::Clamp(SpurTime / FMath::Max(FullGallopBuildTime, 0.1f), 0.f, 1.f);
		OutSpeed = FMath::Lerp(GallopSpeed, FullGallopSpeed, FMath::SmoothStep(0.f, 1.f, Build));
	}
	else
	{
		OutSpeed = Amount > 0.75f ? CanterSpeed : FMath::Lerp(WalkSpeed, TrotSpeed, (Amount - 0.2f) / 0.55f);
	}
	if (bJumpQueued)
	{
		bJumpQueued = false;
		if (!bAirborne)
		{
			bAirborne = true;
			AirZ = GetActorLocation().Z;
			VelZ = JumpVelocity * FMath::Lerp(0.85f, 1.1f, FMath::Clamp(Speed / GallopSpeed, 0.f, 1.f));
		}
	}
}

void AAyHorse::ThinkGoal(float Dt, float& OutYaw, float& OutSpeed)
{
	const FVector Loc = GetActorLocation();
	const FVector To = FVector(Goal.X - Loc.X, Goal.Y - Loc.Y, 0.f);
	const float Dist = To.Size();
	if (Dist <= GoalStop)
	{
		OutYaw = Yaw;
		OutSpeed = 0.f;
		return;
	}
	OutYaw = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
	const float Left = Dist - GoalStop;
	float Max = GoalMaxSpeed;
	Max = FMath::Min(Max, FMath::GetMappedRangeValueClamped(FVector2D(0.f, 1200.f), FVector2D(WalkSpeed * 0.5f, WalkSpeed), Left) + FMath::Max(Left - 1200.f, 0.f) * 0.9f);
	OutSpeed = FMath::Min(Max, GoalMaxSpeed);

	AvoidTime -= Dt;
	ProbeTimer -= Dt;
	if (ProbeTimer <= 0.f)
	{
		ProbeTimer = 0.15f;
		const float Look = FMath::Max(250.f, Speed * 0.7f);
		const float Want = AvoidTime > 0.f ? AvoidYaw : OutYaw;
		if (!Probe(Loc, FRotator(0.f, Want, 0.f).Vector(), Look))
		{
			static const float Offsets[] = { 30.f, -30.f, 60.f, -60.f, 95.f, -95.f, 140.f, -140.f };
			bool bFound = false;
			for (const float O : Offsets)
			{
				const float Cand = OutYaw + O;
				if (Probe(Loc, FRotator(0.f, Cand, 0.f).Vector(), Look))
				{
					AvoidYaw = Cand;
					AvoidTime = 1.0f;
					bFound = true;
					break;
				}
			}
			bProbeOk = bFound;
		}
		else
		{
			bProbeOk = true;
		}
	}
	if (AvoidTime > 0.f)
	{
		OutYaw = AvoidYaw;
	}
	if (!bProbeOk)
	{
		OutSpeed = FMath::Min(OutSpeed, WalkSpeed);
	}
}

void AAyHorse::ThinkLed(float Dt, float& OutYaw, float& OutSpeed)
{
	const AActor* L = Leader.Get();
	if (!L)
	{
		Drive = EAyHorseDrive::Idle;
		ThinkIdle(Dt, OutYaw, OutSpeed);
		return;
	}
	const FVector Fwd = L->GetActorForwardVector();
	const FVector Right = L->GetActorRightVector();
	const FVector Slot = L->GetActorLocation() - Fwd * RopeLength * 0.85f + Right * RopeLength * 0.45f;
	const FVector Loc = GetActorLocation();
	const FVector To = FVector(Slot.X - Loc.X, Slot.Y - Loc.Y, 0.f);
	const float Dist = To.Size();
	const AAyHorse* LeadHorse = Cast<AAyHorse>(L);
	const float LeadSpeed = LeadHorse ? FMath::Max(LeadHorse->GetSpeed(), 0.f) : L->GetVelocity().Size2D();
	if (Dist < 60.f && LeadSpeed < 20.f)
	{
		OutYaw = LeadHorse ? LeadHorse->GetYaw() : Yaw;
		OutSpeed = 0.f;
		return;
	}
	OutYaw = Dist > 40.f ? FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)) : (LeadHorse ? LeadHorse->GetYaw() : Yaw);
	OutSpeed = FMath::Clamp(LeadSpeed + (Dist - 30.f) * 1.6f, 0.f, FullGallopSpeed);
	if (Dist < 120.f && LeadSpeed < 20.f)
	{
		OutSpeed = FMath::Min(OutSpeed, WalkSpeed);
	}
}

void AAyHorse::ThinkIdle(float Dt, float& OutYaw, float& OutSpeed)
{
	OutYaw = Yaw;
	OutSpeed = 0.f;
	IdleTime += Dt;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now > NextLook)
	{
		NextLook = Now + FMath::FRandRange(3.f, 9.f);
		LookYawGoal = FMath::FRandRange(-35.f, 35.f);
	}
	if (Now > NextSnort)
	{
		NextSnort = Now + FMath::FRandRange(14.f, 40.f);
		if (FMath::FRand() < 0.7f)
		{
			PlaySnort();
		}
	}
}

void AAyHorse::Move(float Dt, float WantYaw, float WantSpeed)
{
	const FVector Loc = GetActorLocation();
	if (Drive != EAyHorseDrive::Idle)
	{
		IdleTime = 0.f;
	}

	const float SpeedAlpha = FMath::Clamp(FMath::Abs(Speed) / FMath::Max(FullGallopSpeed, 1.f), 0.f, 1.f);
	const float MaxTurn = FMath::Lerp(TurnRate.X, TurnRate.Y, SpeedAlpha);
	const float YawErr = FMath::FindDeltaAngleDegrees(Yaw, WantYaw);
	const float TurnGoal = FMath::Clamp(YawErr * 3.f, -MaxTurn, MaxTurn);
	TurnRateNow = FMath::FInterpTo(TurnRateNow, bAirborne ? TurnGoal * 0.3f : TurnGoal, Dt, 7.f);
	Yaw = FRotator::NormalizeAxis(Yaw + TurnRateNow * Dt);

	float SpeedGoal = WantSpeed;
	if (FMath::Abs(YawErr) > 70.f && WantSpeed > TrotSpeed)
	{
		SpeedGoal = FMath::Max(TrotSpeed, WantSpeed * 0.45f);
	}

	const FVector Fwd = FRotator(0.f, Yaw, 0.f).Vector();
	float AheadZ;
	if (!bAirborne && Ground(Loc + Fwd * 200.f, AheadZ))
	{
		const float GradeDeg = FMath::RadiansToDegrees(FMath::Atan2(AheadZ - GroundZ, 200.f));
		SpeedGoal *= GradeDeg > 0.f
			? FMath::GetMappedRangeValueClamped(FVector2D(5.f, 35.f), FVector2D(1.f, 0.45f), GradeDeg)
			: FMath::GetMappedRangeValueClamped(FVector2D(-5.f, -30.f), FVector2D(1.f, 0.8f), GradeDeg);
	}
	if (WadeDepth > 20.f)
	{
		SpeedGoal *= FMath::GetMappedRangeValueClamped(FVector2D(20.f, MaxWadeDepth), FVector2D(0.75f, 0.35f), WadeDepth);
	}

	const float Rate = SpeedGoal > Speed ? Acceleration * (Speed > GallopSpeed ? 0.6f : 1.f) : Braking;
	if (!bAirborne)
	{
		Speed = FMath::FInterpConstantTo(Speed, SpeedGoal, Dt, Rate);
	}

	const float Step = Speed * Dt;
	FVector Dir = Speed >= 0.f ? Fwd : -Fwd;
	FVector NewLoc = Loc;
	if (FMath::Abs(Step) > 0.1f)
	{
		const float Look = FMath::Max(FMath::Abs(Step) + 90.f, FMath::Abs(Speed) * 0.12f);
		FVector BlockN;
		if (Probe(Loc, Dir, Look, &BlockN))
		{
			NewLoc = Loc + Dir * FMath::Abs(Step);
		}
		else
		{
			const FVector Slide = FVector::VectorPlaneProject(Dir, BlockN).GetSafeNormal2D();
			const float Along = FVector::DotProduct(Slide, Dir);
			if (!Slide.IsNearlyZero() && Along > 0.35f && Probe(Loc, Slide, Look))
			{
				NewLoc = Loc + Slide * FMath::Abs(Step) * Along;
				Speed *= FMath::Lerp(0.96f, 1.f, Along);
			}
			else if (AssistDodge(Loc, Dir, Look, Step, Dt, NewLoc))
			{
			}
			else
			{
				if (Drive == EAyHorseDrive::Player && Speed > GallopSpeed * 0.6f)
				{
					RearTime = 1.1f;
					Impact = 1.f;
					PlayOneShot(RearSound ? RearSound.Get() : WhinnySound.Get(), 1.f);
				}
				else if (Speed > TrotSpeed)
				{
					Impact = FMath::Max(Impact, 0.4f);
				}
				Speed = 0.f;
			}
		}
	}

	float Z;
	FVector N;
	if (Ground(NewLoc, Z, &N))
	{
		WadeDepth = WaterDepthAt(NewLoc, Z);
		if (bAirborne)
		{
			VelZ -= 980.f * 1.3f * Dt;
			AirZ += VelZ * Dt;
			if (AirZ <= Z && VelZ < 0.f)
			{
				bAirborne = false;
				Impact = FMath::Max(Impact, FMath::GetMappedRangeValueClamped(FVector2D(200.f, 800.f), FVector2D(0.4f, 1.f), -VelZ));
				GroundZ = Z;
				PlaySnort();
			}
			NewLoc.Z = bAirborne ? AirZ : Z;
		}
		else
		{
			const float Diff = Z - GroundZ;
			if (Diff < -60.f && Speed > CanterSpeed)
			{
				bAirborne = true;
				AirZ = GroundZ;
				VelZ = 0.f;
				NewLoc.Z = AirZ;
			}
			else
			{
				GroundZ = (!bHasGround || FMath::Abs(Diff) > 200.f) ? Z : FMath::FInterpTo(GroundZ, Z, Dt, 16.f);
				NewLoc.Z = WadeDepth > 150.f ? GroundZ + (WadeDepth - 150.f) : GroundZ;
			}
		}
		bHasGround = true;
	}
	else
	{
		NewLoc = Loc;
		Speed = 0.f;
	}
	SetActorLocationAndRotation(NewLoc, FRotator(0.f, Yaw, 0.f));

	const float ASpd = FMath::Abs(Speed);
	const float RunStart = Species->WalkSpeed * 1.5f;
	const float RunFull = FMath::Max(RunStart + 1.f, Species->RunSpeed * 0.5f);
	RunBlend = FMath::FInterpTo(RunBlend, FMath::SmoothStep(RunStart, RunFull, ASpd), Dt, 4.f);
	const float Stride = FMath::Lerp(Species->WalkStride, Species->RunStride, RunBlend) * (1.f + Species->StrideSpeedGain * FMath::Max(ASpd - Species->RunSpeed, 0.f) / FMath::Max(Species->RunSpeed, 1.f));
	GaitFreq = ASpd / FMath::Max(Stride, 1.f);
	GaitPhase = HorseFrac(GaitPhase + GaitFreq * Dt);
}

void AAyHorse::UpdateFeet(float Dt)
{
	if (!bFeetValid)
	{
		return;
	}
	FootTimer -= Dt;
	if (FootTimer > 0.f)
	{
		return;
	}
	FootTimer = Drive == EAyHorseDrive::Player ? 0.03f : 0.08f;
	const FTransform& Xf = Mesh->GetComponentTransform();
	for (int32 k = 0; k < 4; ++k)
	{
		float G = 0.f;
		float Z;
		if (!bAirborne && Ground(Xf.TransformPosition(FootLocal[k]), Z))
		{
			G = FMath::Clamp(Z - Xf.GetLocation().Z, -80.f, 80.f);
		}
		FootGround[k] = G;
	}
}

void AAyHorse::UpdatePose(float Dt)
{
	if (!AnimInstance)
	{
		AnimInstance = Cast<UAyCreatureAnimInstance>(Mesh->GetAnimInstance());
		if (!AnimInstance)
		{
			return;
		}
	}
	Pose.Speed = Speed;
	Pose.TurnRate = TurnRateNow;
	for (int32 k = 0; k < 4; ++k)
	{
		Pose.FootGround[k] = FootGround[k];
	}
	auto Smooth = [Dt](float& V, float Target, float Rate) { V = FMath::FInterpTo(V, Target, Dt, Rate); };
	const bool bGraze = Drive == EAyHorseDrive::Idle && IdleTime > 6.f && FMath::Fmod(IdleTime, 26.f) > 9.f;
	Smooth(Pose.Graze, bGraze ? 1.f : 0.f, 1.5f);
	Smooth(Pose.Alert, RearTime > 0.f ? 1.f : 0.f, 4.f);
	const float LookGoal = Drive == EAyHorseDrive::Idle ? LookYawGoal : FMath::Clamp(TurnRateNow * 0.25f, -25.f, 25.f);
	Smooth(Pose.LookYaw, LookGoal, 3.f);
	Smooth(Pose.LookWeight, 1.f, 2.f);
	Pose.LookPitch = 0.f;
	Smooth(Pose.StandUp, RearTime > 0.2f ? 0.6f : 0.f, 6.f);
	Pose.Attack = 0.f;
	Pose.Death = 0.f;
	AnimInstance->PoseInput = Pose;
}

void AAyHorse::UpdateAudio(float Dt)
{
	const float ASpd = FMath::Abs(Speed);
	const bool bGround = !bAirborne;
	const float W = bGround ? FMath::Clamp(1.f - FMath::Abs(ASpd - WalkSpeed) / (TrotSpeed - WalkSpeed), 0.f, 1.f) * FMath::Clamp(ASpd / 40.f, 0.f, 1.f) : 0.f;
	const float T = bGround ? FMath::Clamp(1.f - FMath::Abs(ASpd - TrotSpeed) / (CanterSpeed - TrotSpeed), 0.f, 1.f) : 0.f;
	const float G = bGround ? FMath::Clamp((ASpd - TrotSpeed) / (CanterSpeed - TrotSpeed), 0.f, 1.f) : 0.f;
	auto Drive3 = [](UAudioComponent* A, float Volume, float Pitch)
	{
		if (!A || !A->GetSound())
		{
			return;
		}
		if (Volume > 0.01f)
		{
			if (!A->IsPlaying())
			{
				A->Play(FMath::FRandRange(0.f, 2.f));
			}
			A->SetVolumeMultiplier(Volume);
			A->SetPitchMultiplier(Pitch);
		}
		else if (A->IsPlaying())
		{
			A->Stop();
		}
	};
	const float Wet = WadeDepth > 8.f ? 0.35f : 1.f;
	Drive3(HoofWalk, W * 0.8f * Wet, FMath::Clamp(ASpd / WalkSpeed, 0.8f, 1.2f));
	Drive3(HoofTrot, T * 0.9f * Wet, FMath::Clamp(ASpd / TrotSpeed, 0.85f, 1.2f));
	Drive3(HoofGallop, G * Wet * FMath::Lerp(0.9f, 1.25f, GetFullGallopAlpha()), FMath::Clamp(ASpd / 1500.f, 0.85f, 1.45f));
	Drive3(Splash, WadeDepth > 8.f && ASpd > 40.f ? FMath::Clamp(ASpd / CanterSpeed, 0.3f, 1.f) : 0.f, FMath::Clamp(ASpd / 1200.f, 0.8f, 1.3f));
}

FString AAyHorse::GetDebugString() const
{
	return FString::Printf(TEXT("v=%.0f drive=%d sol=%.0f eau=%.0f air=%d bloc=%s"), Speed, int32(Drive), GroundZ, WadeDepth, bAirborne ? 1 : 0, *LastBlock);
}

bool AAyHorse::AssistDodge(const FVector& Loc, const FVector& Dir, float Look, float Step, float Dt, FVector& OutLoc)
{
	if (FMath::Abs(Speed) < TrotSpeed)
	{
		return false;
	}
	static const float Angles[] = { 18.f, 32.f, 48.f };
	for (const float A : Angles)
	{
		for (const float Sign : { DodgeSign, -DodgeSign })
		{
			const FVector Cand = Dir.RotateAngleAxis(A * Sign, FVector::UpVector);
			if (Probe(Loc, Cand, Look))
			{
				DodgeSign = Sign;
				OutLoc = Loc + Cand * FMath::Abs(Step) * FMath::Cos(FMath::DegreesToRadians(A * 0.5f));
				Yaw = FRotator::NormalizeAxis(Yaw + Sign * FMath::Min(A, 120.f * Dt));
				Speed *= FMath::Lerp(0.995f, 0.97f, A / 48.f);
				return true;
			}
		}
	}
	return false;
}
