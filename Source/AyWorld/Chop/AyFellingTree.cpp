#include "Chop/AyFellingTree.h"
#include "AyWorldCharacter.h"
#include "Riding/AyObstacleGrid.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float CreakAngle = 0.06f;
	constexpr float CreakOmega = 0.12f;
	constexpr float Gravity = 980.f;
	const FName FadeParam(TEXT("Fade"));
}

AAyFellingTree::AAyFellingTree()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetMobility(EComponentMobility::Movable);
	RootComponent = Hinge;

	TreeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TreeMesh"));
	TreeMesh->SetupAttachment(Hinge);
	TreeMesh->SetMobility(EComponentMobility::Movable);
	TreeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TreeMesh->SetCanEverAffectNavigation(false);
}

void AAyFellingTree::Init(const FAyChoppableTreeDef& InDef, const FAyChopFX& InFX, const FTransform& InstanceTransform, AAyWorldCharacter* InFeller)
{
	Def = InDef;
	FX = InFX;
	Feller = InFeller;
	if (UAyObstacleGrid* Trees = UAyObstacleGrid::Get(GetWorld()))
	{
		Trees->RemoveNear(InstanceTransform.GetLocation());
	}
	HitsLeft = FMath::Max(Def.HitsToFell, 1);

	const FVector Scale = InstanceTransform.GetScale3D();
	InstanceScale = Scale.Z;
	BaseLocation = InstanceTransform.GetLocation();
	TrunkRadiusWorld = Def.TrunkRadius * FMath::Max(Scale.X, Scale.Y);
	CutHeightWorld = Def.CutHeight * Scale.Z;
	HingeLocation = BaseLocation + FVector(0.f, 0.f, CutHeightWorld);
	TreeHeight = Def.Mesh ? Def.Mesh->GetBounds().GetBox().Max.Z * Scale.Z : 2000.f;

	SetActorLocationAndRotation(HingeLocation, FQuat::Identity);
	TreeMesh->SetStaticMesh(Def.Mesh);
	TreeMesh->SetWorldTransform(InstanceTransform);
}

bool AAyFellingTree::ReceiveChop(const FVector& HitPoint, const FVector& FromLocation)
{
	if (State != EState::Standing)
	{
		return false;
	}
	UWorld* World = GetWorld();
	const FVector Away = (BaseLocation - FromLocation).GetSafeNormal2D();
	const FVector Toward = -Away;
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Away);

	AAyDebrisBurst::Spawn(World, FX.Chips, HitPoint, (-Side * 0.9f + Toward * 0.35f + FVector(0.f, 0.f, 0.55f)), FVector(3.f));
	AAyDebrisBurst::Spawn(World, FX.ChipDust, HitPoint, Toward + FVector(0.f, 0.f, 0.3f), FVector(4.f));

	if (Def.Foliage.IsValid())
	{
		const FVector CanopyLow = BaseLocation + FVector(0.f, 0.f, TreeHeight * Def.CanopyStart);
		const float Spread = FMath::Max(TreeHeight * 0.12f, 150.f);
		AAyDebrisBurst::Spawn(World, Def.Foliage, CanopyLow + FVector(0.f, 0.f, TreeHeight * (1.f - Def.CanopyStart) * 0.4f),
			FVector(0.f, 0.f, -1.f), FVector(Spread, Spread, TreeHeight * (1.f - Def.CanopyStart) * 0.35f));
	}

	PlaySound(FX.ChopSound, HitPoint, 1.f, FMath::FRandRange(0.92f, 1.08f));

	WobbleAxis = FVector::CrossProduct(FVector::UpVector, Away).GetSafeNormal();
	WobbleVel += FMath::DegreesToRadians(FMath::FRandRange(2.2f, 3.f));

	--HitsLeft;
	if (HitsLeft <= 0)
	{
		const float Yaw = FMath::FRandRange(-12.f, 12.f);
		FallDir = Away.RotateAngleAxis(Yaw, FVector::UpVector);
		FallAxis = FVector::CrossProduct(FVector::UpVector, FallDir).GetSafeNormal();
		BeginCreak();
		return true;
	}
	return false;
}

void AAyFellingTree::BeginCreak()
{
	State = EState::Creaking;
	StateTime = 0.f;
	SpawnStump();
	StopAngle = ComputeStopAngle();

	const float TimeToImpact = FX.CreakTime + SimulateImpactTime(CreakAngle, CreakOmega);
	if (FX.FallSound)
	{
		if (TimeToImpact >= FX.FallSoundCrashTime)
		{
			FallSoundDelay = TimeToImpact - FX.FallSoundCrashTime;
		}
		else
		{
			PlaySound(FX.FallSound, HingeLocation + FVector(0.f, 0.f, TreeHeight * 0.3f), 1.f, 1.f, FX.FallSoundCrashTime - TimeToImpact);
		}
	}
}

void AAyFellingTree::BeginFall()
{
	State = EState::Falling;
	StateTime = 0.f;
	Theta = CreakAngle;
	Omega = CreakOmega;
}

float AAyFellingTree::ComputeStopAngle() const
{
	UWorld* World = GetWorld();
	const float Length = FMath::Max(TreeHeight - CutHeightWorld, 200.f);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AyFellGround), false);
	Query.AddIgnoredActor(this);
	float Best = FMath::DegreesToRadians(120.f);
	for (const float Frac : { 0.25f, 0.45f, 0.65f, 0.85f })
	{
		const float X = Length * Frac;
		const FVector At = HingeLocation + FallDir * X;
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, Length), At - FVector(0.f, 0.f, Length * 1.5f), ECC_WorldStatic, Query))
		{
			const float H = Hit.ImpactPoint.Z - HingeLocation.Z + TrunkRadiusWorld * (1.f - Frac) * 0.8f;
			Best = FMath::Min(Best, FMath::Atan2(X, H));
		}
	}
	return FMath::Clamp(Best, FMath::DegreesToRadians(55.f), FMath::DegreesToRadians(120.f));
}

float AAyFellingTree::SimulateImpactTime(float Theta0, float Omega0) const
{
	const float Length = FMath::Max(TreeHeight - CutHeightWorld, 200.f);
	const float K = 3.f * Gravity / (2.f * Length);
	float T = 0.f, Th = Theta0, Om = Omega0;
	const float Dt = 1.f / 240.f;
	while (Th < StopAngle && T < 20.f)
	{
		Om += K * FMath::Sin(Th) * Dt;
		Th += Om * Dt;
		T += Dt;
	}
	return T;
}

void AAyFellingTree::SpawnStump()
{
	if (!FX.StumpMesh)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Rot(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
	if (AStaticMeshActor* Stump = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), BaseLocation, Rot, Params))
	{
		UStaticMeshComponent* SMC = Stump->GetStaticMeshComponent();
		SMC->SetMobility(EComponentMobility::Movable);
		SMC->SetStaticMesh(FX.StumpMesh);
		const float S = TrunkRadiusWorld / FMath::Max(FX.StumpRadius, 1.f);
		Stump->SetActorScale3D(FVector(S, S, S * 1.1f));
		Stump->SetActorLocation(BaseLocation - FVector(0.f, 0.f, 6.f * S));
	}
}

void AAyFellingTree::OnGroundImpact()
{
	bImpactDone = true;
	UWorld* World = GetWorld();
	const FVector TrunkDir = Hinge->GetUpVector();
	const float Length = FMath::Max(TreeHeight - CutHeightWorld, 200.f);
	const FVector Start = HingeLocation + TrunkDir * Length * 0.2f;
	const FVector Line = TrunkDir * Length * 0.75f;

	AAyDebrisBurst::Spawn(World, FX.FallDust, Start, FVector::UpVector, FVector(60.f, 60.f, 10.f), Line);
	if (Def.Foliage.IsValid())
	{
		FAyDebrisParams Leaves = Def.Foliage;
		Leaves.Count = FMath::Min(Leaves.Count * 3, 200);
		Leaves.Speed = FVector2D(150.f, 400.f);
		AAyDebrisBurst::Spawn(World, Leaves, HingeLocation + TrunkDir * Length * 0.5f, FVector::UpVector, FVector(150.f, 150.f, 60.f), TrunkDir * Length * 0.45f);
	}
	if (AAyWorldCharacter* Char = Feller.Get())
	{
		const float Dist = FVector::Dist(Char->GetActorLocation(), HingeLocation + TrunkDir * Length * 0.5f);
		const float Strength = FMath::GetMappedRangeValueClamped(FVector2D(500.f, 4000.f), FVector2D(1.f, 0.1f), Dist);
		Char->AddCameraKick(-1.6f * Strength, FMath::FRandRange(-0.6f, 0.6f) * Strength, 3.f * Strength);
		Char->NotifyTreeFelled();
	}
}

void AAyFellingTree::BeginVanish()
{
	State = EState::Vanishing;
	StateTime = 0.f;
	FadeInstances.Reset();
	for (int32 i = 0; i < TreeMesh->GetNumMaterials(); ++i)
	{
		const TObjectPtr<UMaterialInterface>* Fade = FX.FadeMaterials.Find(TreeMesh->GetMaterial(i));
		if (Fade && *Fade)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(*Fade, this);
			MID->SetScalarParameterValue(FadeParam, 1.f);
			TreeMesh->SetMaterial(i, MID);
			FadeInstances.Add(MID);
		}
	}
}

void AAyFellingTree::FinishVanish()
{
	if (AAyWorldCharacter* Char = Feller.Get())
	{
		const int32 Amount = FMath::Max(1, FMath::RoundToInt(Def.WoodYield * FMath::Clamp(InstanceScale, 0.6f, 1.6f)));
		Char->AddWood(Amount);
		PlaySound(FX.WoodSound, Char->GetActorLocation());
	}
	Destroy();
}

void AAyFellingTree::PlaySound(USoundBase* Sound, const FVector& At, float Volume, float Pitch, float StartTime) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, At, Volume, Pitch, StartTime, FX.Attenuation);
	}
}

void AAyFellingTree::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	StateTime += Dt;

	if (FallSoundDelay >= 0.f)
	{
		FallSoundDelay -= Dt;
		if (FallSoundDelay < 0.f)
		{
			PlaySound(FX.FallSound, HingeLocation + FVector(0.f, 0.f, TreeHeight * 0.3f));
		}
	}

	{
		const float Stiffness = 55.f;
		const float Damping = 2.f * 0.12f * FMath::Sqrt(Stiffness);
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(Dt / 0.008f), 1, 8);
		for (int32 i = 0; i < Steps; ++i)
		{
			const float H = Dt / Steps;
			WobbleVel += (-Stiffness * WobbleAngle - Damping * WobbleVel) * H;
			WobbleAngle += WobbleVel * H;
		}
	}

	switch (State)
	{
	case EState::Standing:
		Hinge->SetWorldRotation(FQuat(WobbleAxis, WobbleAngle));
		break;

	case EState::Creaking:
	{
		const float A = FMath::Clamp(StateTime / FMath::Max(FX.CreakTime, 0.05f), 0.f, 1.f);
		const float Jerk = 0.004f * FMath::Sin(StateTime * 23.f) * (1.f - A);
		Theta = CreakAngle * FMath::InterpEaseIn(0.f, 1.f, A, 2.f) + Jerk;
		Hinge->SetWorldRotation(FQuat(FallAxis, Theta) * FQuat(WobbleAxis, WobbleAngle * (1.f - A)));
		if (A >= 1.f)
		{
			BeginFall();
		}
		break;
	}

	case EState::Falling:
	{
		const float Length = FMath::Max(TreeHeight - CutHeightWorld, 200.f);
		const float K = 3.f * Gravity / (2.f * Length);
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(Dt / (1.f / 240.f)), 1, 16);
		for (int32 i = 0; i < Steps; ++i)
		{
			const float H = Dt / Steps;
			Omega += K * FMath::Sin(Theta) * H;
			Theta += Omega * H;
			if (Theta >= StopAngle && Omega > 0.f)
			{
				Theta = StopAngle;
				if (!bImpactDone)
				{
					OnGroundImpact();
				}
				Omega = Bounces < 2 ? -Omega * (Bounces == 0 ? 0.16f : 0.08f) : 0.f;
				++Bounces;
			}
		}
		Hinge->SetWorldRotation(FQuat(FallAxis, Theta));
		if (Bounces >= 3 || (bImpactDone && FMath::Abs(Omega) < 0.01f && StopAngle - Theta < 0.005f))
		{
			Theta = StopAngle;
			Hinge->SetWorldRotation(FQuat(FallAxis, Theta));
			State = EState::Settled;
			StateTime = 0.f;
		}
		break;
	}

	case EState::Settled:
		if (StateTime >= FX.SettleTime)
		{
			BeginVanish();
		}
		break;

	case EState::Vanishing:
	{
		const float A = FMath::Clamp(StateTime / FMath::Max(FX.VanishTime, 0.05f), 0.f, 1.f);
		const float Fade = 1.f - FMath::SmoothStep(0.f, 1.f, A);
		for (UMaterialInstanceDynamic* MID : FadeInstances)
		{
			MID->SetScalarParameterValue(FadeParam, Fade);
		}
		if (A >= 1.f)
		{
			FinishVanish();
		}
		break;
	}
	}
}
