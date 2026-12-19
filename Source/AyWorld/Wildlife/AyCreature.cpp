#include "Wildlife/AyCreature.h"
#include "Wildlife/AyCreatureSpecies.h"
#include "Wildlife/AyWildlifeDirector.h"
#include "AyWorldCharacter.h"
#include "Survival/AySurvivalComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	const TCHAR* FootBone[4] = { TEXT("fl_end"), TEXT("fr_end"), TEXT("hl_end"), TEXT("hr_end") };

	float YawTo(const FVector& From, const FVector& To)
	{
		const FVector D = To - From;
		return FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	}
}

AAyCreature::AAyCreature()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	BodyCapsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("BodyCapsule"));
	BodyCapsule->SetupAttachment(Root);
	BodyCapsule->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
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
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Mesh->bEnableUpdateRateOptimizations = true;

	for (FVector& F : FootLocal)
	{
		F = FVector::ZeroVector;
	}
}

void AAyCreature::BeginPlay()
{
	Super::BeginPlay();
}

void AAyCreature::Init(const UAyCreatureSpecies* InSpecies, AAyWildlifeDirector* InDirector, int32 InGroup, const FVector& InHome, float InScale, int32 InSeed)
{
	Species = InSpecies;
	Director = InDirector;
	GroupIndex = InGroup;
	Home = InHome;
	Scale = InScale;
	Rng.Initialize(InSeed);
	SeedF = Rng.FRand();
	if (!Species || !Species->Mesh)
	{
		SetActorTickEnabled(false);
		return;
	}
	Health = Species->MaxHealth * FMath::Lerp(0.85f, 1.15f, Rng.FRand());
	WanderR = Species->WanderRadius;
	Yaw = GetActorRotation().Yaw;
	DesiredYaw = Yaw;

	Mesh->SetSkeletalMesh(Species->Mesh);
	Mesh->SetRelativeScale3D(FVector(Scale));
	Mesh->SetAnimInstanceClass(UAyCreatureAnimInstance::StaticClass());
	AnimInstance = Cast<UAyCreatureAnimInstance>(Mesh->GetAnimInstance());
	Mesh->SetCastShadow(true);
	switch (Species->Body)
	{
	case EAyCreatureBody::Bird: Mesh->LDMaxDrawDistance = 150000.f; break;
	case EAyCreatureBody::Fish: Mesh->LDMaxDrawDistance = 5000.f; Mesh->SetCastShadow(false); break;
	default: Mesh->LDMaxDrawDistance = 40000.f; break;
	}
	Mesh->CachedMaxDrawDistance = Mesh->LDMaxDrawDistance;

	BodyCapsule->SetCapsuleSize(Species->BodyRadius * Scale, (Species->BodyHalfLength + Species->BodyRadius) * Scale);
	BodyCapsule->SetRelativeLocation(FVector(0.f, 0.f, Species->BodyCenterHeight * Scale));
	if (Species->Body != EAyCreatureBody::Quadruped)
	{
		BodyCapsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
	if (Species->Body == EAyCreatureBody::Bird)
	{
		BodyCapsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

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
		const int32 B = Ref.FindBoneIndex(FName(FootBone[k]));
		bFeetValid &= B != INDEX_NONE;
		FootLocal[k] = B != INDEX_NONE ? CS[B].GetLocation() : FVector::ZeroVector;
	}

	Attenuation = NewObject<USoundAttenuation>(this);
	Attenuation->Attenuation.bAttenuate = true;
	Attenuation->Attenuation.bSpatialize = true;
	Attenuation->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	Attenuation->Attenuation.AttenuationShapeExtents = FVector(300.f);
	Attenuation->Attenuation.FalloffDistance = Species->CallRange;

	const float Now = GetWorld()->GetTimeSeconds();
	NextCallTime = Now + Rng.FRandRange(5.f, Species->CallInterval.Y);
	NextJump = Now + Rng.FRandRange(60.f, 240.f);

	Pose.Body = Species->Body;
	Pose.Species = Species;
	Pose.Seed = SeedF;

	if (Species->Body == EAyCreatureBody::Bird)
	{
		FlyCenter = Home;
		FlyRadius = Rng.FRandRange(Species->CircleRadius.X, Species->CircleRadius.Y);
		FlyAltitude = Rng.FRandRange(Species->FlightHeight.X, Species->FlightHeight.Y);
		FlyAngle = Rng.FRandRange(0.f, 2.f * UE_PI);
		Speed = FMath::Lerp(Species->WalkSpeed, Species->RunSpeed, 0.5f);
		SetState(EAyCreatureState::Fly, 1e9f);
	}
	else if (Species->Body == EAyCreatureBody::Fish)
	{
		SwimZ = GetActorLocation().Z;
		MoveTarget = Home;
		SetState(EAyCreatureState::Swim, 1e9f);
	}
	else
	{
		GroundZ = GetActorLocation().Z;
		bHasGround = true;
		SetState(Rng.FRand() < Species->GrazeShare ? EAyCreatureState::Graze : EAyCreatureState::Idle, Rng.FRandRange(2.f, 10.f));
	}
}

FVector AAyCreature::GetBodyCenter() const
{
	const float H = Species ? Species->BodyCenterHeight : 50.f;
	const float R = Species ? Species->BodyRadius : 20.f;
	return GetActorLocation() + FVector(0.f, 0.f, FMath::Lerp(H, R, DeathAlpha) * Scale);
}

void AAyCreature::ApplyViewLod(float Distance)
{
	if (!Species || bDormant)
	{
		return;
	}
	bSeen = Mesh->WasRecentlyRendered(0.3f);
	const bool bBird = Species->Body == EAyCreatureBody::Bird;
	float Interval;
	if (Distance < 3000.f)
	{
		Interval = 0.f;
	}
	else if (!bSeen)
	{
		Interval = 0.25f;
	}
	else
	{
		Interval = Distance < 12000.f ? 0.f : (Distance < 25000.f ? 0.033f : 0.066f);
	}
	SetActorTickInterval(Interval);
	const bool bWantShadow = Species->Body != EAyCreatureBody::Fish && (bBird ? Distance < 15000.f : Distance < 8000.f);
	if (bWantShadow != bShadow)
	{
		bShadow = bWantShadow;
		Mesh->SetCastShadow(bShadow);
	}
}

void AAyCreature::SetDormant(bool bInDormant)
{
	if (bDormant == bInDormant || State == EAyCreatureState::Hide)
	{
		return;
	}
	bDormant = bInDormant;
	SetActorTickEnabled(!bDormant);
	Mesh->SetVisibility(!bDormant);
	if (Species && Species->Body != EAyCreatureBody::Bird)
	{
		BodyCapsule->SetCollisionEnabled(bDormant ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	}
}

void AAyCreature::SetState(EAyCreatureState NewState, float Duration)
{
	State = NewState;
	StateTime = 0.f;
	StateDuration = Duration > 0.f ? Duration : Rng.FRandRange(3.f, 8.f);
	if (NewState == EAyCreatureState::Wander)
	{
		PickWanderTarget();
	}
}

FVector AAyCreature::GroupCenter() const
{
	const AAyWildlifeDirector* Dir = Director.Get();
	if (!Dir || !Species || Species->HerdRadius <= 0.f)
	{
		return Home;
	}
	FVector Sum = FVector::ZeroVector;
	int32 N = 0;
	for (const TWeakObjectPtr<AAyCreature>& W : Dir->GetCreatures())
	{
		const AAyCreature* C = W.Get();
		if (C && C->GroupIndex == GroupIndex && !C->IsDead() && !C->IsDormant())
		{
			Sum += C->GetActorLocation();
			++N;
		}
	}
	return N > 0 ? Sum / N : Home;
}

void AAyCreature::PickWanderTarget()
{
	const FVector Loc = GetActorLocation();
	const FVector Herd = GroupCenter();
	FVector Base = Home;
	if (Species && Species->HerdRadius > 0.f && FVector::Dist2D(Loc, Herd) > Species->HerdRadius * 0.6f)
	{
		Base = Herd;
	}
	else if (Species && FVector::Dist2D(Loc, Home) < WanderR * 0.7f)
	{
		Base = Loc;
	}
	const float R = Species ? FMath::Min(WanderR * 0.5f, Species->HerdRadius > 0.f ? Species->HerdRadius : WanderR * 0.5f) : 1000.f;
	const float A = Rng.FRandRange(0.f, 2.f * UE_PI);
	const float D = Rng.FRandRange(0.3f, 1.f) * R;
	MoveTarget = Base + FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, 0.f);
}

void AAyCreature::PlaySound(USoundBase* Sound, float Volume, float RangeScale)
{
	if (!Sound || !Species)
	{
		return;
	}
	const float Pitch = Species->SoundPitch * FMath::Lerp(0.94f, 1.06f, Rng.FRand()) / FMath::Sqrt(FMath::Max(Scale, 0.3f));
	UGameplayStatics::PlaySoundAtLocation(this, Sound, GetBodyCenter(), Volume, Pitch, 0.f, Attenuation);
}

FText AAyCreature::GetLootPrompt() const
{
	return NSLOCTEXT("AyWorld", "TakeMeat", "Prendre la viande");
}

int32 AAyCreature::TakeMeat()
{
	const int32 N = HasMeat() ? MeatLeft : 0;
	MeatLeft = 0;
	if (N > 0)
	{
		DeadTime = FMath::Max(DeadTime, 200.f);
	}
	return N;
}

bool AAyCreature::TestHit(const FVector& Start, const FVector& Dir, float Length, float Tolerance, FVector& OutPoint, float& OutDistance) const
{
	if (!Species || bDormant || State == EAyCreatureState::Hide)
	{
		return false;
	}
	const FVector C = GetBodyCenter();
	const FVector Axis = GetActorForwardVector() * (Species->BodyHalfLength * Scale);
	const float R = Species->BodyRadius * Scale;
	FVector OnBody, OnRay;
	FMath::SegmentDistToSegmentSafe(C - Axis, C + Axis, Start, Start + Dir * Length, OnBody, OnRay);
	const float D = FVector::Dist(OnBody, OnRay);
	if (D > R + Tolerance)
	{
		return false;
	}
	OutPoint = OnBody + (OnRay - OnBody).GetSafeNormal(UE_SMALL_NUMBER, -Dir) * FMath::Min(R, D);
	OutDistance = FVector::Dist(Start, OnRay);
	return true;
}

bool AAyCreature::ReceiveHit(float Damage, const FVector& HitPoint, AActor* HitInstigator)
{
	if (State == EAyCreatureState::Dead || !Species)
	{
		return false;
	}
	UWorld* World = GetWorld();
	Health -= Damage;
	LastHitTime = World->GetTimeSeconds();
	Pose.HitAge = 0.f;
	ThreatActor = HitInstigator;
	Threat = HitInstigator ? HitInstigator->GetActorLocation() : HitPoint;
	PlaySound(Species->HurtSound, 1.f);

	if (Health <= 0.f)
	{
		const FVector Away = GetActorLocation() - Threat;
		DeathSide = FVector::DotProduct(GetActorRightVector(), Away) >= 0.f ? 1.f : -1.f;
		State = EAyCreatureState::Dead;
		StateTime = 0.f;
		MeatLeft = Species->MeatCount;
		Speed = 0.f;
		BodyCapsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		if (Species->Body == EAyCreatureBody::Fish)
		{
			MeatLeft = FMath::Max(Species->MeatCount, 1);
		}
		if (AAyWildlifeDirector* Dir = Director.Get())
		{
			Dir->AlertGroup(this, false);
		}
		return true;
	}

	switch (Species->Temper)
	{
	case EAyCreatureTemper::Timid:
		SetState(EAyCreatureState::Flee, Rng.FRandRange(10.f, 18.f));
		PlaySound(Species->FleeSound, 0.8f);
		break;
	default:
		bProvoked = true;
		SetState(EAyCreatureState::Charge, Species->ChargeTime);
		PlaySound(Species->AttackSound, 1.f);
		break;
	}
	if (AAyWildlifeDirector* Dir = Director.Get())
	{
		Dir->AlertGroup(this, bProvoked);
	}
	return false;
}

void AAyCreature::OnGroupAlert(const FVector& ThreatLocation, bool bInProvoked)
{
	if (!Species || State == EAyCreatureState::Dead || bDormant || State == EAyCreatureState::Hide || State == EAyCreatureState::Charge)
	{
		return;
	}
	Threat = ThreatLocation;
	if (bInProvoked && Species->Temper == EAyCreatureTemper::Wary)
	{
		bProvoked = true;
		SetState(EAyCreatureState::Charge, Species->ChargeTime * Rng.FRandRange(0.8f, 1.2f));
		return;
	}
	if (State != EAyCreatureState::Flee && Species->Body == EAyCreatureBody::Quadruped)
	{
		SetState(EAyCreatureState::Flee, Rng.FRandRange(8.f, 15.f));
	}
}

void AAyCreature::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Species || !Species->Mesh)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 0.3f);
	if (!bSeen && Mesh->WasRecentlyRendered(0.1f))
	{
		bSeen = true;
		SetActorTickInterval(0.f);
	}
	StateTime += Dt;
	AttackCooldownLeft -= Dt;
	Pose.HitAge += Dt;
	AAyWorldCharacter* Player = Cast<AAyWorldCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));

	if (State == EAyCreatureState::Dead)
	{
		UpdateDeath(Dt);
		UpdatePose(Dt);
		return;
	}
	if (TreadmillSpeed >= 0.f)
	{
		Speed = TreadmillSpeed * Scale;
		TurnRateNow = 0.f;
		State = EAyCreatureState::Wander;
		if (bSeen)
		{
			UpdateFeet(Dt);
		}
		UpdatePose(Dt);
		return;
	}
	Think(Dt, Player);
	if (!bSeen && State != EAyCreatureState::Dead)
	{
		switch (Species->Body)
		{
		case EAyCreatureBody::Quadruped: MoveGround(Dt); break;
		case EAyCreatureBody::Bird: MoveFly(Dt); break;
		case EAyCreatureBody::Fish: MoveSwim(Dt, Player); break;
		}
		return;
	}
	switch (Species->Body)
	{
	case EAyCreatureBody::Quadruped:
		MoveGround(Dt);
		if (bSeen)
		{
			UpdateFeet(Dt);
		}
		break;
	case EAyCreatureBody::Bird:
		MoveFly(Dt);
		break;
	case EAyCreatureBody::Fish:
		MoveSwim(Dt, Player);
		break;
	}
	UpdatePose(Dt);
}

void AAyCreature::Think(float Dt, AAyWorldCharacter* Player)
{
	if (Species->Body != EAyCreatureBody::Quadruped)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		if (Species->CallSound && Now > NextCallTime)
		{
			PlaySound(Species->CallSound, 1.f);
			NextCallTime = Now + Rng.FRandRange(Species->CallInterval.X, Species->CallInterval.Y);
		}
		return;
	}

	UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	const FVector Loc = GetActorLocation();
	const bool bPlayerAlive = Player && !(Player->GetSurvivalComponent() && Player->GetSurvivalComponent()->IsDead());
	const FVector PL = bPlayerAlive ? Player->GetActorLocation() : FVector(1e9f);
	const float Dist = bPlayerAlive ? FVector::Dist(PL, Loc) : 1e9f;
	float Noise = 1.f;
	if (bPlayerAlive)
	{
		const float PlayerSpeed = Player->GetVelocity().Size2D();
		Noise = Player->IsSprinting() ? 1.6f : FMath::Lerp(0.45f, 1.f, FMath::Clamp(PlayerSpeed / 440.f, 0.f, 1.f));
		const FVector ToPlayer = (PL - Loc).GetSafeNormal2D();
		if (FVector::DotProduct(GetActorForwardVector(), ToPlayer) < -0.5f)
		{
			Noise *= 0.6f;
		}
		if (State == EAyCreatureState::Graze)
		{
			Noise *= 0.75f;
		}
	}
	const float FleeD = Species->FleeDistance * Noise;
	const float AlertD = Species->AlertDistance * Noise;
	const float LookAtPlayer = YawTo(Loc, PL);
	const bool bCalm = State == EAyCreatureState::Idle || State == EAyCreatureState::Graze || State == EAyCreatureState::Wander;

	if (bCalm && Species->CallSound && Now > NextCallTime)
	{
		PlaySound(Species->CallSound, 1.f);
		NextCallTime = Now + Rng.FRandRange(Species->CallInterval.X, Species->CallInterval.Y);
	}

	if (bCalm && bPlayerAlive)
	{
		switch (Species->Temper)
		{
		case EAyCreatureTemper::Aggressive:
			if (Dist < FleeD) { SetState(EAyCreatureState::Charge, Species->ChargeTime); PlaySound(Species->AttackSound); }
			else if (Dist < AlertD) { SetState(EAyCreatureState::Warn, 20.f); PlaySound(Species->AlarmSound); }
			break;
		case EAyCreatureTemper::Wary:
			if (Dist < FleeD) { SetState(EAyCreatureState::Flee, Rng.FRandRange(6.f, 10.f)); }
			else if (Dist < AlertD) { SetState(EAyCreatureState::Watch, Rng.FRandRange(12.f, 25.f)); }
			break;
		default:
			if (Dist < FleeD)
			{
				SetState(EAyCreatureState::Flee, Rng.FRandRange(8.f, 15.f));
				Threat = PL;
				if (Now - LastAlarmTime > 6.f)
				{
					LastAlarmTime = Now;
					PlaySound(Species->AlarmSound);
					PlaySound(Species->FleeSound, 0.7f);
				}
				if (AAyWildlifeDirector* Dir = Director.Get())
				{
					Dir->AlertGroup(this, false);
				}
			}
			else if (Dist < AlertD)
			{
				SetState(EAyCreatureState::Alert, Rng.FRandRange(3.f, 7.f));
				if (Species->bCanStandUp && Now - LastAlarmTime > 8.f)
				{
					LastAlarmTime = Now;
					PlaySound(Species->AlarmSound);
				}
			}
			break;
		}
	}

	auto FacePlayer = [&]() { DesiredYaw = LookAtPlayer; };
	auto Away = [&](const FVector& From) { return YawTo(From, Loc) + Rng.FRandRange(-20.f, 20.f) * Dt; };

	switch (State)
	{
	case EAyCreatureState::Idle:
		DesiredSpeed = 0.f;
		if (StateTime > StateDuration)
		{
			if (Rng.FRand() < Species->GrazeShare) SetState(EAyCreatureState::Graze, Rng.FRandRange(6.f, 18.f));
			else SetState(EAyCreatureState::Wander, 40.f);
		}
		break;
	case EAyCreatureState::Graze:
	{
		const float Cycle = FMath::Fmod(StateTime + SeedF * 10.f, 7.f);
		DesiredSpeed = Cycle < 1.2f ? Species->WalkSpeed * 0.35f : 0.f;
		if (Cycle < 0.05f)
		{
			DesiredYaw = Yaw + Rng.FRandRange(-40.f, 40.f);
		}
		if (StateTime > StateDuration)
		{
			SetState(Rng.FRand() < 0.5f ? EAyCreatureState::Idle : EAyCreatureState::Wander, Rng.FRandRange(2.f, 6.f));
		}
		break;
	}
	case EAyCreatureState::Wander:
		DesiredSpeed = Species->WalkSpeed;
		if (AvoidTime <= 0.f)
		{
			DesiredYaw = YawTo(Loc, MoveTarget);
		}
		if (FVector::Dist2D(Loc, MoveTarget) < 150.f * Scale || StateTime > StateDuration)
		{
			SetState(Rng.FRand() < Species->GrazeShare ? EAyCreatureState::Graze : EAyCreatureState::Idle, Rng.FRandRange(4.f, 12.f));
		}
		break;
	case EAyCreatureState::Alert:
		DesiredSpeed = 0.f;
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, LookAtPlayer)) > 110.f)
		{
			FacePlayer();
		}
		if (Dist < FleeD)
		{
			SetState(EAyCreatureState::Flee, Rng.FRandRange(8.f, 15.f));
			Threat = PL;
			PlaySound(Species->AlarmSound);
			PlaySound(Species->FleeSound, 0.7f);
			if (AAyWildlifeDirector* Dir = Director.Get())
			{
				Dir->AlertGroup(this, false);
			}
		}
		else if (StateTime > StateDuration)
		{
			SetState(Dist > AlertD ? EAyCreatureState::Idle : EAyCreatureState::Graze, Rng.FRandRange(3.f, 6.f));
		}
		break;
	case EAyCreatureState::Flee:
	{
		DesiredSpeed = Species->RunSpeed;
		if (bPlayerAlive && Dist < Species->CalmDistance)
		{
			Threat = PL;
		}
		if (Species->bCanStandUp)
		{
			if (AvoidTime <= 0.f)
			{
				DesiredYaw = YawTo(Loc, Home);
			}
			if (FVector::Dist2D(Loc, Home) < 80.f)
			{
				SetState(EAyCreatureState::Hide, Rng.FRandRange(15.f, 30.f));
				break;
			}
		}
		else if (AvoidTime <= 0.f)
		{
			FVector AwayDir = (Loc - Threat).GetSafeNormal2D();
			const FVector ToHerd = (GroupCenter() - Loc).GetSafeNormal2D();
			const FVector ToHome = (Home - Loc).GetSafeNormal2D();
			const float HomeW = FMath::Clamp(FVector::Dist2D(Loc, Home) / (WanderR * 1.4f) - 0.5f, 0.f, 1.f);
			AwayDir = (AwayDir + ToHerd * 0.25f + ToHome * HomeW).GetSafeNormal2D();
			DesiredYaw = FMath::RadiansToDegrees(FMath::Atan2(AwayDir.Y, AwayDir.X)) + 12.f * FMath::Sin(StateTime * 0.7f + SeedF * 6.f);
		}
		if ((Dist > Species->CalmDistance && StateTime > 4.f) || StateTime > 30.f)
		{
			SetState(EAyCreatureState::Alert, Rng.FRandRange(3.f, 6.f));
		}
		break;
	}
	case EAyCreatureState::Watch:
		FacePlayer();
		if (Dist < AlertD * 0.55f)
		{
			DesiredSpeed = Species->RunSpeed * 0.35f;
			DesiredYaw = Away(PL);
		}
		else
		{
			DesiredSpeed = 0.f;
		}
		if (Dist < FleeD) SetState(EAyCreatureState::Flee, Rng.FRandRange(5.f, 9.f));
		else if (Dist > AlertD * 1.25f || StateTime > StateDuration) SetState(EAyCreatureState::Wander, 40.f);
		break;
	case EAyCreatureState::Warn:
		DesiredSpeed = 0.f;
		FacePlayer();
		if (FMath::Fmod(StateTime, 4.f) < Dt)
		{
			PlaySound(Species->AlarmSound);
		}
		if (Dist < FleeD) { SetState(EAyCreatureState::Charge, Species->ChargeTime); PlaySound(Species->AttackSound); }
		else if (Dist > AlertD * 1.2f || StateTime > StateDuration) SetState(EAyCreatureState::Wander, 40.f);
		break;
	case EAyCreatureState::Charge:
	{
		const float Reach = Species->AttackRange * Scale + Species->BodyHalfLength * Scale;
		if (!bPlayerAlive || StateTime > StateDuration)
		{
			bProvoked = false;
			Threat = PL;
			SetState(EAyCreatureState::Flee, Rng.FRandRange(5.f, 8.f));
			break;
		}
		DesiredYaw = LookAtPlayer;
		DesiredSpeed = Dist > Reach * 0.8f ? Species->RunSpeed : 0.f;
		if (AttackAnim <= 0.f && AttackCooldownLeft <= 0.f && Dist < Reach)
		{
			AttackAnim = 0.001f;
			bAttackHitDone = false;
			AttackCooldownLeft = Species->AttackCooldown;
			PlaySound(Species->AttackSound);
		}
		break;
	}
	case EAyCreatureState::Hide:
		DesiredSpeed = 0.f;
		if (StateTime > StateDuration && Dist > FleeD * 1.5f)
		{
			Mesh->SetVisibility(true);
			SetState(EAyCreatureState::Alert, 6.f);
		}
		break;
	default:
		break;
	}

	if (AttackAnim > 0.f)
	{
		AttackAnim += Dt / 0.7f;
		if (!bAttackHitDone && AttackAnim > 0.4f)
		{
			bAttackHitDone = true;
			const float Reach = (Species->AttackRange + Species->BodyHalfLength) * Scale * 1.25f;
			if (bPlayerAlive && Dist < Reach)
			{
				if (UAySurvivalComponent* Surv = Player->GetSurvivalComponent())
				{
					Surv->ApplyDamage(Species->AttackDamage);
				}
				Player->AddCameraKick(-4.f, Rng.FRandRange(-5.f, 5.f), 4.f);
				Player->LaunchCharacter((PL - Loc).GetSafeNormal2D() * 500.f + FVector(0.f, 0.f, 220.f), true, false);
			}
		}
		if (AttackAnim >= 1.f)
		{
			AttackAnim = 0.f;
		}
	}

	const bool bWatchPlayer = State == EAyCreatureState::Alert || State == EAyCreatureState::Watch || State == EAyCreatureState::Warn || State == EAyCreatureState::Charge;
	if (bWatchPlayer)
	{
		LookYawGoal = FMath::FindDeltaAngleDegrees(Yaw, LookAtPlayer);
	}
	else if (Now > NextLookChange)
	{
		NextLookChange = Now + Rng.FRandRange(2.f, 6.f);
		LookYawGoal = Rng.FRand() < 0.4f ? Rng.FRandRange(-70.f, 70.f) : 0.f;
	}
}

bool AAyCreature::TraceGround(const FVector& At, FVector& OutPoint, FVector& OutNormal) const
{
	float Z;
	if (AAyWildlifeDirector::GroundHeight(GetWorld(), At, Z, &OutNormal, this))
	{
		OutPoint = FVector(At.X, At.Y, Z);
		return true;
	}
	return false;
}

bool AAyCreature::ProbeGround(const FVector& From, const FVector& Dir, float Distance, bool bAllowFarFromHome) const
{
	const FVector Target = From + Dir * Distance;
	FVector P, N;
	if (!TraceGround(Target, P, N))
	{
		return false;
	}
	const float MaxSlope = Species->MaxSlope;
	if (FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(N.Z, -1.f, 1.f))) > MaxSlope + 8.f)
	{
		return false;
	}
	if (FMath::Abs(P.Z - From.Z) > Distance * FMath::Tan(FMath::DegreesToRadians(FMath::Min(MaxSlope + 10.f, 80.f))))
	{
		return false;
	}
	FHitResult Hit;
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AyCreatureProbe), false, this);
	const float H = Species->BodyCenterHeight * Scale;
	const float R = FMath::Max(Species->BodyRadius * Scale * 0.6f, 8.f);
	if (GetWorld()->SweepSingleByObjectType(Hit, From + FVector(0.f, 0.f, H), Target + FVector(0.f, 0.f, H + (P.Z - From.Z)), FQuat::Identity, Objects, FCollisionShape::MakeSphere(R), Query))
	{
		return false;
	}
	if (const AAyWildlifeDirector* Dir2 = Director.Get())
	{
		if (Dir2->QueryWater(Target, 60.f).bInWater)
		{
			return false;
		}
	}
	if (!bAllowFarFromHome && FVector::Dist2D(Target, Home) > WanderR && FVector::Dist2D(Target, Home) > FVector::Dist2D(From, Home))
	{
		return false;
	}
	return true;
}

void AAyCreature::MoveGround(float Dt)
{
	if (State == EAyCreatureState::Hide)
	{
		const float Sink = FMath::Clamp(StateTime / 0.5f, 0.f, 1.f);
		Mesh->SetRelativeLocation(FVector(0.f, 0.f, -60.f * Scale * Sink));
		if (Sink >= 1.f)
		{
			Mesh->SetVisibility(false);
		}
		Speed = 0.f;
		return;
	}
	if (!Mesh->GetRelativeLocation().IsNearlyZero())
	{
		Mesh->SetRelativeLocation(FMath::VInterpTo(Mesh->GetRelativeLocation(), FVector::ZeroVector, Dt, 4.f));
	}

	const bool bFleeing = State == EAyCreatureState::Flee || State == EAyCreatureState::Charge;
	AvoidTime -= Dt;
	ProbeTimer -= Dt;
	const FVector Loc = GetActorLocation();
	if (ProbeTimer <= 0.f && DesiredSpeed > 1.f)
	{
		ProbeTimer = 0.15f;
		const float Look = FMath::Max(150.f * Scale, Speed * 0.6f);
		const float Want = AvoidTime > 0.f ? AvoidYaw : DesiredYaw;
		if (!ProbeGround(Loc, FRotator(0.f, Want, 0.f).Vector(), Look, bFleeing))
		{
			static const float Offsets[] = { 35.f, -35.f, 70.f, -70.f, 110.f, -110.f, 160.f, -160.f };
			bool bFound = false;
			const float Sign = (SeedF > 0.5f) ? 1.f : -1.f;
			for (const float O : Offsets)
			{
				const float Cand = Want + O * Sign;
				if (ProbeGround(Loc, FRotator(0.f, Cand, 0.f).Vector(), Look, bFleeing))
				{
					AvoidYaw = Cand;
					AvoidTime = 1.2f;
					bFound = true;
					break;
				}
			}
			if (!bFound)
			{
				DesiredSpeed = 0.f;
				if (State == EAyCreatureState::Wander)
				{
					PickWanderTarget();
				}
			}
		}
	}
	const float WantYaw = AvoidTime > 0.f ? AvoidYaw : DesiredYaw;
	const float YawErr = FMath::FindDeltaAngleDegrees(Yaw, WantYaw);
	const float MaxTurn = Species->TurnRate * (Speed > Species->RunSpeed * 0.5f ? 0.65f : 1.f);
	TurnRateNow = FMath::FInterpTo(TurnRateNow, FMath::Clamp(YawErr * 3.f, -MaxTurn, MaxTurn), Dt, 6.f);
	Yaw = FRotator::NormalizeAxis(Yaw + TurnRateNow * Dt);
	const float SpeedGoal = DesiredSpeed * (FMath::Abs(YawErr) > 75.f ? 0.25f : 1.f);
	const float Accel = Species->Acceleration * (SpeedGoal < Speed ? 1.6f : 1.f);
	Speed = FMath::FInterpConstantTo(Speed, SpeedGoal, Dt, Accel);

	FVector NewLoc = Loc + FRotator(0.f, Yaw, 0.f).Vector() * Speed * Dt;
	FVector P, N;
	if (TraceGround(NewLoc, P, N))
	{
		const float Diff = P.Z - GroundZ;
		GroundZ = (!bHasGround || FMath::Abs(Diff) > 150.f) ? P.Z : FMath::FInterpTo(GroundZ, P.Z, Dt, 14.f);
		bHasGround = true;
		NewLoc.Z = GroundZ;
	}
	else
	{
		NewLoc = Loc;
		Speed = 0.f;
	}
	SetActorLocationAndRotation(NewLoc, FRotator(0.f, Yaw, 0.f));
}

void AAyCreature::UpdateFeet(float Dt)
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
	FootTimer = 0.08f;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const bool bNear = Player && FVector::DistSquared(Player->GetActorLocation(), GetActorLocation()) < FMath::Square(9000.f);
	const FTransform& Xf = Mesh->GetComponentTransform();
	for (int32 k = 0; k < 4; ++k)
	{
		float G = 0.f;
		FVector P, N;
		if (bNear && TraceGround(Xf.TransformPosition(FootLocal[k]), P, N))
		{
			G = FMath::Clamp((P.Z - Xf.GetLocation().Z) / FMath::Max(Scale, 0.1f), -80.f, 80.f);
		}
		FootGround[k] = G;
	}
}

void AAyCreature::MoveFly(float Dt)
{
	const FVector Loc = GetActorLocation();
	const float T = GetWorld()->GetTimeSeconds() * 0.02f + SeedF * 10.f;
	const FVector Drift = FVector(FMath::Sin(T * 1.3f), FMath::Cos(T * 0.9f), 0.f) * Species->WanderRadius * 0.5f;
	FlyCenter = FMath::VInterpTo(FlyCenter, Home + Drift, Dt, 0.05f);

	const float Dir = SeedF > 0.5f ? 1.f : -1.f;
	FlyAngle += Dir * Speed / FMath::Max(FlyRadius, 500.f) * Dt;
	FVector Target = FlyCenter + FVector(FMath::Cos(FlyAngle), FMath::Sin(FlyAngle), 0.f) * FlyRadius;

	ProbeTimer -= Dt;
	if (ProbeTimer <= 0.f)
	{
		ProbeTimer = 0.5f;
		float Z;
		if (AAyWildlifeDirector::LandscapeHeight(GetWorld(), Target, Z))
		{
			GroundZ = Z;
			bHasGround = true;
		}
		else if (!bHasGround)
		{
			GroundZ = Home.Z;
		}
	}
	const float Alt = FlyAltitude * (1.f + 0.25f * FMath::Sin(GetWorld()->GetTimeSeconds() * 0.05f + SeedF * 20.f));
	Target.Z = FMath::Max(GroundZ + Alt, Loc.Z - 2000.f);
	const float NewZ = FMath::FInterpTo(Loc.Z, Target.Z, Dt, 0.3f);
	Climb = FMath::FInterpTo(Climb, FMath::Clamp((NewZ - Loc.Z) / FMath::Max(Dt, 1e-3f) * 0.05f, -20.f, 20.f), Dt, 2.f);
	FVector NewLoc(Target.X, Target.Y, NewZ);
	if (FVector::Dist(Loc, NewLoc) > Speed * 3.f)
	{
		NewLoc = FMath::VInterpTo(Loc, NewLoc, Dt, 1.f);
	}

	FlapTimer -= Dt;
	if (FlapTimer <= 0.f)
	{
		const bool bFlap = Rng.FRand() > Species->GlideShare;
		FlapTimer = bFlap ? Rng.FRandRange(1.f, 3.f) : Rng.FRandRange(3.f, 9.f);
		FlapWeight = bFlap ? 1.f : 0.f;
	}
	Pose.FlapWeight = FMath::FInterpTo(Pose.FlapWeight, FMath::Max(FlapWeight, FMath::Clamp(Climb / 8.f, 0.f, 1.f)), Dt, 3.f);

	const FVector Vel = (NewLoc - Loc) / FMath::Max(Dt, 1e-3f);
	const float NewYaw = Vel.SizeSquared2D() > 1.f ? FMath::RadiansToDegrees(FMath::Atan2(Vel.Y, Vel.X)) : Yaw;
	TurnRateNow = FMath::FindDeltaAngleDegrees(Yaw, NewYaw) / FMath::Max(Dt, 1e-3f);
	Yaw = NewYaw;
	const float WantBank = Dir * FMath::RadiansToDegrees(FMath::Atan(Speed * Speed / (980.f * FMath::Max(FlyRadius, 500.f))));
	Bank = FMath::FInterpTo(Bank, FMath::Clamp(WantBank, -40.f, 40.f), Dt, 1.5f);
	SetActorLocationAndRotation(NewLoc, FRotator(Climb * 0.5f, Yaw, Bank));
}

void AAyCreature::MoveSwim(float Dt, AAyWorldCharacter* Player)
{
	const AAyWildlifeDirector* Dir = Director.Get();
	const FVector Loc = GetActorLocation();
	const UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	const FAyWaterInfo Here = Dir ? Dir->QueryWater(Loc) : FAyWaterInfo();
	const FAyWaterInfo AtHome = Dir ? Dir->QueryWater(Home) : FAyWaterInfo();
	const float Surface = Here.bInWater ? Here.SurfaceZ : (AtHome.bInWater ? AtHome.SurfaceZ : Home.Z + 40.f);

	if (JumpTime >= 0.f)
	{
		JumpTime += Dt;
		const float Dur = 0.9f;
		const float A = JumpTime / Dur;
		const FVector Fwd = GetActorForwardVector();
		FVector P = JumpStart + Fwd * 120.f * A;
		P.Z = Surface - 20.f + 4.f * 90.f * A * (1.f - A);
		SetActorLocationAndRotation(P, FRotator(FMath::Lerp(45.f, -55.f, A), Yaw, 0.f));
		if (A >= 1.f)
		{
			JumpTime = -1.f;
			SwimZ = Surface - 30.f;
			PlaySound(Species->FleeSound, 0.9f);
		}
		return;
	}

	const float PDist = Player ? FVector::Dist(Player->GetActorLocation(), Loc) : 1e9f;
	if (DartTime <= 0.f && PDist < Species->FleeDistance)
	{
		DartTime = Rng.FRandRange(1.2f, 2.2f);
		FVector AwayDir = (Loc - Player->GetActorLocation()).GetSafeNormal2D();
		if (Here.bInWater && !Here.bLake && !Here.Downstream.IsNearlyZero())
		{
			AwayDir = FVector::DotProduct(AwayDir, Here.Downstream) >= 0.f ? Here.Downstream : -Here.Downstream;
		}
		DartDir = AwayDir;
		MoveTarget = Loc + DartDir * Rng.FRandRange(300.f, 700.f);
	}
	DartTime -= Dt;
	Dart = FMath::FInterpTo(Dart, DartTime > 0.f ? 1.f : 0.f, Dt, 6.f);

	if (DartTime <= 0.f && (StateTime > StateDuration || FVector::Dist2D(Loc, MoveTarget) < 40.f))
	{
		StateTime = 0.f;
		StateDuration = Rng.FRandRange(3.f, 9.f);
		const float R = AtHome.bLake ? 900.f : 120.f;
		const float A = Rng.FRandRange(0.f, 2.f * UE_PI);
		MoveTarget = Home + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * Rng.FRandRange(0.2f, 1.f) * R;
		if (Dir && !Dir->QueryWater(MoveTarget, -60.f).bInWater)
		{
			MoveTarget = Home;
		}
	}
	const FVector ToTarget = (MoveTarget - Loc) * FVector(1.f, 1.f, 0.f);
	const float Cruise = AtHome.bLake ? Species->WalkSpeed : Species->WalkSpeed * 0.5f;
	DesiredSpeed = DartTime > 0.f ? Species->RunSpeed : FMath::Min(Cruise, ToTarget.Size() * 1.5f);
	if (!AtHome.bLake && DartTime <= 0.f && !Here.Downstream.IsNearlyZero())
	{
		DesiredYaw = YawTo(FVector::ZeroVector, -Here.Downstream) + 10.f * FMath::Sin(Now * 0.6f + SeedF * 9.f);
	}
	else if (ToTarget.SizeSquared() > 1.f)
	{
		DesiredYaw = FMath::RadiansToDegrees(FMath::Atan2(ToTarget.Y, ToTarget.X));
	}
	const float YawErr = FMath::FindDeltaAngleDegrees(Yaw, DesiredYaw);
	TurnRateNow = FMath::FInterpTo(TurnRateNow, FMath::Clamp(YawErr * 3.f, -Species->TurnRate, Species->TurnRate), Dt, 5.f);
	Yaw = FRotator::NormalizeAxis(Yaw + TurnRateNow * Dt);
	Speed = FMath::FInterpConstantTo(Speed, DesiredSpeed, Dt, Species->Acceleration);

	FVector Move = ToTarget.GetSafeNormal() * Speed * Dt;
	if (DartTime > 0.f)
	{
		Move = FRotator(0.f, Yaw, 0.f).Vector() * Speed * Dt;
	}
	FVector NewLoc = Loc + Move;
	if (Dir && !Dir->QueryWater(NewLoc, -30.f).bInWater)
	{
		NewLoc = Loc;
		DartTime = 0.f;
		MoveTarget = Home;
	}

	FVector Bed, N;
	const float Depth = FMath::Lerp(Species->SwimDepth.X, Species->SwimDepth.Y, 0.5f + 0.5f * FMath::Sin(Now * 0.2f + SeedF * 12.f));
	float WantZ = Surface - Depth * Scale;
	if (TraceGround(FVector(NewLoc.X, NewLoc.Y, Surface), Bed, N))
	{
		WantZ = FMath::Max(WantZ, Bed.Z + 12.f * Scale);
		WantZ = FMath::Min(WantZ, Surface - 8.f * Scale);
	}
	SwimZ = FMath::FInterpTo(SwimZ, WantZ, Dt, 1.5f);
	NewLoc.Z = SwimZ;
	SetActorLocationAndRotation(NewLoc, FRotator(0.f, Yaw, 0.f));

	if (AtHome.bLake && Now > NextJump && PDist < 6000.f && PDist > 800.f)
	{
		NextJump = Now + Rng.FRandRange(90.f, 300.f);
		JumpTime = 0.f;
		JumpStart = NewLoc;
		PlaySound(Species->FleeSound, 0.7f);
	}
}

void AAyCreature::UpdateDeath(float Dt)
{
	DeathAlpha = FMath::Min(DeathAlpha + Dt / 0.9f, 1.f);
	DeadTime += Dt;
	if (Species->Body == EAyCreatureBody::Fish)
	{
		if (const AAyWildlifeDirector* Dir = Director.Get())
		{
			const FAyWaterInfo W = Dir->QueryWater(GetActorLocation());
			if (W.bInWater)
			{
				FVector L = GetActorLocation();
				L.Z = FMath::FInterpTo(L.Z, W.SurfaceZ - 4.f, Dt, 0.8f);
				SetActorLocation(L);
			}
		}
	}
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const float D = Player ? FVector::Dist(Player->GetActorLocation(), GetActorLocation()) : 1e9f;
	if ((DeadTime > 240.f && D > 6000.f) || (MeatLeft == 0 && DeadTime > 30.f && D > 3000.f) || DeadTime > 900.f)
	{
		if (AAyWildlifeDirector* Dir = Director.Get())
		{
			Dir->NotifyCreatureRemoved(this);
		}
		Destroy();
	}
}

void AAyCreature::UpdatePose(float Dt)
{
	if (!AnimInstance)
	{
		AnimInstance = Cast<UAyCreatureAnimInstance>(Mesh->GetAnimInstance());
		if (!AnimInstance)
		{
			return;
		}
	}
	const float InvScale = 1.f / FMath::Max(Scale, 0.1f);
	Pose.Speed = Speed * InvScale;
	Pose.TurnRate = TurnRateNow;
	for (int32 k = 0; k < 4; ++k)
	{
		Pose.FootGround[k] = FootGround[k];
	}
	auto Smooth = [Dt](float& V, float Target, float Rate) { V = FMath::FInterpTo(V, Target, Dt, Rate); };
	const bool bWatch = State == EAyCreatureState::Alert || State == EAyCreatureState::Watch || State == EAyCreatureState::Warn || State == EAyCreatureState::Charge;
	Smooth(Pose.Graze, State == EAyCreatureState::Graze && Speed < Species->WalkSpeed * 0.5f ? 1.f : 0.f, 2.f);
	Smooth(Pose.Alert, bWatch && State != EAyCreatureState::Charge ? 1.f : 0.f, 3.f);
	const bool bStand = Species->bCanStandUp && (State == EAyCreatureState::Alert || (State == EAyCreatureState::Idle && FMath::Fmod(StateTime + SeedF * 5.f, 9.f) < 4.f));
	Smooth(Pose.StandUp, bStand && Speed < 20.f ? 1.f : 0.f, 4.f);
	Smooth(Pose.LookYaw, LookYawGoal, 3.f);
	Smooth(Pose.LookWeight, State == EAyCreatureState::Flee ? 0.f : 1.f, 2.f);
	Pose.LookPitch = 0.f;
	Pose.Attack = AttackAnim > 0.f ? FMath::Sin(UE_PI * FMath::Clamp(AttackAnim, 0.f, 1.f)) : 0.f;
	Pose.Death = DeathAlpha;
	Pose.DeathSide = DeathSide;
	Pose.Climb = Climb;
	Pose.Dart = Dart;
	AnimInstance->PoseInput = Pose;
}
