#include "Chop/AyDebrisBurst.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

AAyDebrisBurst::AAyDebrisBurst()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	SetCanBeDamaged(false);

	Instances = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Instances"));
	Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Instances->SetCastShadow(false);
	Instances->SetGenerateOverlapEvents(false);
	Instances->SetCanEverAffectNavigation(false);
	Instances->NumCustomDataFloats = 1;
	Instances->SetMobility(EComponentMobility::Movable);
	RootComponent = Instances;
}

AAyDebrisBurst* AAyDebrisBurst::Spawn(UWorld* World, const FAyDebrisParams& Params, const FVector& Origin, const FVector& Direction,
	const FVector& SpawnExtent, const FVector& SpawnLine, USceneComponent* Target, const FVector& TargetLocation)
{
	if (!World || !Params.IsValid())
	{
		return nullptr;
	}
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.ObjectFlags |= RF_Transient;
	AAyDebrisBurst* Burst = World->SpawnActor<AAyDebrisBurst>(AAyDebrisBurst::StaticClass(), FTransform::Identity, SpawnParams);
	if (Burst)
	{
		Burst->Init(Params, Origin, Direction, SpawnExtent, SpawnLine, Target, TargetLocation);
	}
	return Burst;
}

float AAyDebrisBurst::TraceGround(const FVector& At) const
{
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AyDebrisGround), false);
	Query.AddIgnoredActor(this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 150.f), At - FVector(0.f, 0.f, 3000.f), ECC_WorldStatic, Query))
	{
		return Hit.ImpactPoint.Z;
	}
	return At.Z - 3000.f;
}

void AAyDebrisBurst::Init(const FAyDebrisParams& InParams, const FVector& Origin, const FVector& Direction, const FVector& SpawnExtent,
	const FVector& SpawnLine, USceneComponent* InTarget, const FVector& InTargetLocation)
{
	Params = InParams;
	Target = InTarget;
	TargetLocation = InTargetLocation;
	Instances->SetStaticMesh(Params.Mesh);
	if (Params.Material)
	{
		for (int32 i = 0; i < FMath::Max(Instances->GetNumMaterials(), 1); ++i)
		{
			Instances->SetMaterial(i, Params.Material);
		}
	}

	const FVector Dir = Direction.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const float ConeRad = FMath::DegreesToRadians(Params.ConeAngle);
	const bool bWide = !SpawnLine.IsNearlyZero() || SpawnExtent.Size2D() > 150.f;
	const float SharedGround = bWide ? 0.f : TraceGround(Origin);

	Particles.SetNum(Params.Count);
	Transforms.SetNum(Params.Count);
	for (int32 i = 0; i < Params.Count; ++i)
	{
		FParticle& P = Particles[i];
		const FVector Jitter(FMath::FRandRange(-1.f, 1.f) * SpawnExtent.X, FMath::FRandRange(-1.f, 1.f) * SpawnExtent.Y, FMath::FRandRange(-1.f, 1.f) * SpawnExtent.Z);
		P.Pos = Origin + SpawnLine * FMath::FRand() + Jitter;
		P.Vel = FMath::VRandCone(Dir, ConeRad) * FMath::FRandRange(Params.Speed.X, Params.Speed.Y);
		P.Rot = FQuat(FVector(FMath::VRand()), FMath::FRandRange(0.f, 2.f * UE_PI));
		P.SpinAxis = FMath::VRand();
		P.SpinRate = FMath::DegreesToRadians(FMath::FRandRange(0.3f, 1.f) * Params.Spin);
		P.Age = 0.f;
		P.Life = FMath::FRandRange(Params.Life.X, Params.Life.Y);
		P.Scale = FMath::FRandRange(Params.Size.X, Params.Size.Y);
		P.GroundZ = bWide ? TraceGround(P.Pos) : SharedGround;
		P.Phase = FMath::FRandRange(0.f, 2.f * UE_PI);
		P.bResting = false;
		Transforms[i] = FTransform(P.Rot, P.Pos, FVector(KINDA_SMALL_NUMBER));
	}
	Instances->AddInstances(Transforms, false, true);
	Tick(0.f);
}

void AAyDebrisBurst::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	const FVector Goal = Target.IsValid() ? Target->GetComponentLocation() : TargetLocation;
	int32 Alive = 0;

	for (int32 i = 0; i < Particles.Num(); ++i)
	{
		FParticle& P = Particles[i];
		if (P.Age >= P.Life)
		{
			Transforms[i].SetScale3D(FVector(KINDA_SMALL_NUMBER));
			Instances->SetCustomDataValue(i, 0, 0.f, false);
			continue;
		}
		++Alive;
		P.Age += Dt;

		if (!P.bResting)
		{
			switch (Params.Motion)
			{
			case EAyDebrisMotion::Ballistic:
				P.Vel.Z -= Params.Gravity * Dt;
				P.Vel *= FMath::Exp(-Params.Drag * Dt);
				break;
			case EAyDebrisMotion::Flutter:
			{
				P.Vel.Z -= Params.Gravity * Dt;
				P.Vel *= FMath::Exp(-Params.Drag * Dt);
				const float Sway = FMath::Sin(P.Age * 9.f + P.Phase);
				P.Vel += FVector(FMath::Cos(P.Phase), FMath::Sin(P.Phase), 0.f) * Sway * 260.f * Dt;
				break;
			}
			case EAyDebrisMotion::Drift:
				P.Vel *= FMath::Exp(-Params.Drag * Dt);
				P.Vel.Z += 25.f * Dt;
				break;
			case EAyDebrisMotion::Homing:
			{
				P.Vel *= FMath::Exp(-Params.Drag * Dt);
				if (P.Age > Params.HomingDelay)
				{
					const FVector ToGoal = Goal - P.Pos;
					const float Dist = ToGoal.Size();
					if (Dist < 40.f)
					{
						P.Age = P.Life;
						continue;
					}
					const FVector Desired = ToGoal / Dist;
					const float Ramp = FMath::Clamp((P.Age - Params.HomingDelay) * 2.f, 0.f, 1.f);
					P.Vel += Desired * Params.HomingAccel * Ramp * Dt;
					const FVector Lateral = P.Vel - Desired * FVector::DotProduct(P.Vel, Desired);
					P.Vel -= Lateral * FMath::Min(4.f * Ramp * Dt, 1.f);
				}
				else
				{
					P.Vel.Z += 60.f * Dt;
				}
				break;
			}
			}
			P.Pos += P.Vel * Dt;
			P.Rot = (FQuat(P.SpinAxis, P.SpinRate * Dt) * P.Rot).GetNormalized();

			if (Params.Motion != EAyDebrisMotion::Homing && Params.Motion != EAyDebrisMotion::Drift && P.Pos.Z < P.GroundZ + 0.5f)
			{
				P.Pos.Z = P.GroundZ + 0.5f;
				if (Params.Motion == EAyDebrisMotion::Flutter || FMath::Abs(P.Vel.Z) < 60.f)
				{
					P.bResting = true;
					P.Vel = FVector::ZeroVector;
					const FRotator Flat = P.Rot.Rotator();
					P.Rot = FRotator(0.f, Flat.Yaw, 0.f).Quaternion();
				}
				else
				{
					P.Vel.Z = -P.Vel.Z * Params.Bounce;
					P.Vel.X *= 0.5f;
					P.Vel.Y *= 0.5f;
					P.SpinRate *= 0.5f;
				}
			}
		}

		const float In = Params.FadeIn > 0.f ? FMath::Clamp(P.Age / Params.FadeIn, 0.f, 1.f) : 1.f;
		const float Out = Params.FadeOut > 0.f ? FMath::Clamp((P.Life - P.Age) / Params.FadeOut, 0.f, 1.f) : 1.f;
		const float Fade = In * Out;
		float S = P.Scale * (1.f + Params.Grow * (P.Age / P.Life));
		if (Params.bShrinkOut)
		{
			S *= FMath::SmoothStep(0.f, 1.f, Out);
		}
		if (Params.Motion == EAyDebrisMotion::Homing)
		{
			S *= FMath::Clamp(FVector::Dist(P.Pos, Goal) / 250.f, 0.25f, 1.f);
		}
		Transforms[i] = FTransform(P.Rot, P.Pos, Params.ShapeScale * FMath::Max(S, KINDA_SMALL_NUMBER));
		Instances->SetCustomDataValue(i, 0, Fade * Params.Opacity, false);
	}

	Instances->BatchUpdateInstancesTransforms(0, Transforms, true, true, true);
	if (Alive == 0 && DeltaSeconds > 0.f)
	{
		Destroy();
	}
}
