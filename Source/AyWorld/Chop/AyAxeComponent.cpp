#include "Chop/AyAxeComponent.h"
#include "AyWorldCharacter.h"
#include "Wildlife/AyCreature.h"
#include "Wildlife/AyWildlifeDirector.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectIterator.h"

namespace
{
	float ApplyEase(EAyAxeEase Ease, float A)
	{
		switch (Ease)
		{
		case EAyAxeEase::In:     return A * A * A;
		case EAyAxeEase::Out:    return 1.f - FMath::Pow(1.f - A, 3.f);
		case EAyAxeEase::Linear: return A;
		default:                 return FMath::SmoothStep(0.f, 1.f, A);
		}
	}

	FAyAxeSwingKey Key(float Time, const FVector& Loc, const FRotator& Rot, EAyAxeEase Ease)
	{
		FAyAxeSwingKey K;
		K.Time = Time;
		K.Location = Loc;
		K.Rotation = Rot;
		K.Ease = Ease;
		return K;
	}
}

UAyAxeComponent::UAyAxeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	SwingKeys = {
		Key(0.00f, FVector::ZeroVector, FRotator::ZeroRotator, EAyAxeEase::Linear),
		Key(0.30f, FVector(-6.f, 4.f, 12.f), FRotator(50.f, -8.f, -20.f), EAyAxeEase::InOut),
		Key(0.40f, FVector(-8.f, 5.f, 14.f), FRotator(56.f, -10.f, -24.f), EAyAxeEase::Out),
		Key(0.56f, FVector(16.f, -16.f, -4.f), FRotator(-50.f, 20.f, 15.f), EAyAxeEase::In),
		Key(0.68f, FVector(20.f, -24.f, -14.f), FRotator(-75.f, 28.f, 20.f), EAyAxeEase::Out),
		Key(1.10f, FVector::ZeroVector, FRotator::ZeroRotator, EAyAxeEase::InOut),
	};
	RecoilKeys = {
		Key(0.00f, FVector::ZeroVector, FRotator::ZeroRotator, EAyAxeEase::Linear),
		Key(0.12f, FVector(8.f, -8.f, 0.f), FRotator(-30.f, 12.f, 8.f), EAyAxeEase::Out),
		Key(0.60f, FVector::ZeroVector, FRotator::ZeroRotator, EAyAxeEase::InOut),
	};
}

void UAyAxeComponent::BeginPlay()
{
	Super::BeginPlay();
	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		LastControlRotation = Pawn->GetControlRotation();
	}
}

AAyWorldCharacter* UAyAxeComponent::GetCharacter() const
{
	return Cast<AAyWorldCharacter>(GetOwner());
}

void UAyAxeComponent::Equip()
{
	if (bEquipped || !ViewModelMesh)
	{
		return;
	}
	bEquipped = true;
	EquipAlpha = 0.f;
	ViewModel = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("AxeViewModel"));
	ViewModel->SetStaticMesh(ViewModelMesh);
	ViewModel->SetMobility(EComponentMobility::Movable);
	ViewModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ViewModel->SetCastShadow(false);
	ViewModel->SetOnlyOwnerSee(true);
	ViewModel->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	ViewModel->SetupAttachment(this);
	ViewModel->RegisterComponent();
	if (bChopsTrees)
	{
		RefreshTreeComponents();
	}
}

bool UAyAxeComponent::Unequip()
{
	if (!bEquipped)
	{
		return true;
	}
	if (bSwinging)
	{
		return false;
	}
	bEquipped = false;
	EquipAlpha = 0.f;
	bTreeInReach = false;
	if (ViewModel)
	{
		ViewModel->DestroyComponent();
		ViewModel = nullptr;
	}
	return true;
}

FVector UAyAxeComponent::GetViewModelLocation() const
{
	return ViewModel ? ViewModel->Bounds.Origin : GetComponentLocation();
}

bool UAyAxeComponent::StartSwing()
{
	if (!bEquipped || bSwinging || EquipAlpha < 0.9f || SwingKeys.Num() < 2)
	{
		return false;
	}
	bSwinging = true;
	bImpactResolved = false;
	bHit = false;
	SwingTime = 0.f;
	RecoilTime = 0.f;
	HitStopLeft = 0.f;
	if (SwingSound)
	{
		UGameplayStatics::PlaySound2D(this, SwingSound, 0.6f, FMath::FRandRange(0.94f, 1.06f), 0.f);
	}
	return true;
}

void UAyAxeComponent::RefreshTreeComponents()
{
	TreeComponents.Reset();
	UWorld* World = GetWorld();
	if (!World || Trees.Num() == 0)
	{
		return;
	}
	for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
	{
		UInstancedStaticMeshComponent* Comp = *It;
		if (Comp->GetWorld() != World || !Comp->IsRegistered() || Comp->GetInstanceCount() == 0)
		{
			continue;
		}
		const UStaticMesh* Mesh = Comp->GetStaticMesh();
		if (Trees.ContainsByPredicate([Mesh](const FAyChoppableTreeDef& D) { return D.Mesh == Mesh; }))
		{
			TreeComponents.Add(Comp);
		}
	}
}

bool UAyAxeComponent::FindTarget(FAyTreeTarget& Out) const
{
	const AAyWorldCharacter* Char = GetCharacter();
	if (!Char || !Char->GetFirstPersonCameraComponent())
	{
		return false;
	}
	FVector EyeLoc;
	FRotator EyeRot;
	Char->GetActorEyesViewPoint(EyeLoc, EyeRot);
	const FVector Dir = EyeRot.Vector();
	const FVector2D Dir2D(Dir.X, Dir.Y);
	const float Dir2DLen = Dir2D.Size();
	if (Dir2DLen < 0.15f)
	{
		return false;
	}
	const float Tolerance = 14.f;
	float BestT = TNumericLimits<float>::Max();

	auto TestTrunk = [&](const FVector& Base, float Radius, float& OutT, FVector& OutPoint) -> bool
	{
		const FVector2D Rel(Base.X - EyeLoc.X, Base.Y - EyeLoc.Y);
		const float TClosest = FVector2D::DotProduct(Rel, Dir2D) / (Dir2DLen * Dir2DLen);
		const FVector2D Closest2D = FVector2D(EyeLoc.X, EyeLoc.Y) + Dir2D * TClosest;
		const float D = FVector2D::Distance(Closest2D, FVector2D(Base.X, Base.Y));
		if (D > Radius + Tolerance)
		{
			return false;
		}
		const float Inside = FMath::Sqrt(FMath::Max(Radius * Radius - D * D, 0.f)) / Dir2DLen;
		const float T = FMath::Max(TClosest - Inside, 0.f);
		if (T > Reach + Radius)
		{
			return false;
		}
		FVector P = EyeLoc + Dir * T;
		const float Height = P.Z - Base.Z;
		if (Height < 15.f || Height > MaxStrikeHeight)
		{
			return false;
		}
		const FVector Radial = FVector(P.X - Base.X, P.Y - Base.Y, 0.f).GetSafeNormal(UE_SMALL_NUMBER, -FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal());
		OutPoint = FVector(Base.X, Base.Y, P.Z) + Radial * Radius;
		OutT = T;
		return true;
	};

	for (const TWeakObjectPtr<AAyFellingTree>& Weak : ActiveTrees)
	{
		const AAyFellingTree* Tree = Weak.Get();
		float T;
		FVector P;
		if (Tree && Tree->IsStanding() && TestTrunk(Tree->GetBase(), Tree->GetTrunkRadius(), T, P) && T < BestT)
		{
			BestT = T;
			Out = FAyTreeTarget();
			Out.Felling = const_cast<AAyFellingTree*>(Tree);
			Out.HitPoint = P;
			Out.Distance = T;
		}
	}

	const FVector SphereCenter = EyeLoc + Dir * Reach * 0.5f;
	const float SphereRadius = Reach * 0.5f + 150.f;
	for (UInstancedStaticMeshComponent* Comp : TreeComponents)
	{
		if (!IsValid(Comp) || !Comp->IsRegistered())
		{
			continue;
		}
		const FBoxSphereBounds CompBounds = Comp->Bounds;
		if (FVector::Dist(CompBounds.Origin, SphereCenter) > CompBounds.SphereRadius + SphereRadius)
		{
			continue;
		}
		const int32 DefIndex = Trees.IndexOfByPredicate([Comp](const FAyChoppableTreeDef& D) { return D.Mesh == Comp->GetStaticMesh(); });
		if (DefIndex == INDEX_NONE)
		{
			continue;
		}
		const FAyChoppableTreeDef& Def = Trees[DefIndex];
		for (const int32 Index : Comp->GetInstancesOverlappingSphere(SphereCenter, SphereRadius, true))
		{
			FTransform Xf;
			if (!Comp->GetInstanceTransform(Index, Xf, true))
			{
				continue;
			}
			const FVector S = Xf.GetScale3D();
			const float Radius = Def.TrunkRadius * FMath::Max(S.X, S.Y);
			float T;
			FVector P;
			if (TestTrunk(Xf.GetLocation(), Radius, T, P) && T < BestT)
			{
				BestT = T;
				Out = FAyTreeTarget();
				Out.Component = Comp;
				Out.Instance = Index;
				Out.DefIndex = DefIndex;
				Out.HitPoint = P;
				Out.Distance = T;
			}
		}
	}
	if (BestT == TNumericLimits<float>::Max())
	{
		return false;
	}

	FHitResult Block;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AyAxeBlock), false, GetOwner());
	if (GetWorld()->LineTraceSingleByChannel(Block, EyeLoc, Out.HitPoint - Dir * 5.f, ECC_Visibility, Query))
	{
		return false;
	}
	return true;
}

AAyCreature* UAyAxeComponent::FindCreature(FVector& OutPoint, float& OutDistance) const
{
	const AAyWorldCharacter* Char = GetCharacter();
	const AAyWildlifeDirector* Director = AAyWildlifeDirector::Get(GetWorld());
	if (!Char || !Director)
	{
		return nullptr;
	}
	FVector EyeLoc;
	FRotator EyeRot;
	Char->GetActorEyesViewPoint(EyeLoc, EyeRot);
	const FVector Dir = EyeRot.Vector();
	const float Length = Reach + 40.f;
	AAyCreature* Best = nullptr;
	OutDistance = TNumericLimits<float>::Max();
	for (const TWeakObjectPtr<AAyCreature>& W : Director->GetCreatures())
	{
		AAyCreature* C = W.Get();
		if (!C || C->IsDead() || FVector::DistSquared(C->GetActorLocation(), EyeLoc) > FMath::Square(Length + 600.f))
		{
			continue;
		}
		FVector P;
		float D;
		if (C->TestHit(EyeLoc, Dir, Length, CreatureTolerance, P, D) && D < OutDistance)
		{
			FHitResult Block;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(AyWeaponBlock), false, GetOwner());
			Query.AddIgnoredActor(C);
			if (!GetWorld()->LineTraceSingleByChannel(Block, EyeLoc, P, ECC_Visibility, Query))
			{
				Best = C;
				OutDistance = D;
				OutPoint = P;
			}
		}
	}
	return Best;
}

void UAyAxeComponent::ResolveImpact()
{
	bImpactResolved = true;
	OnImpact.Broadcast();
	AAyWorldCharacter* Char = GetCharacter();
	if (!Char || !bStrikes)
	{
		return;
	}
	FVector BeastPoint;
	float BeastDist = 0.f;
	AAyCreature* Beast = FindCreature(BeastPoint, BeastDist);
	FAyTreeTarget Target;
	const bool bTree = bChopsTrees && FindTarget(Target);
	if (Beast && (!bTree || BeastDist < Target.Distance))
	{
		bHit = true;
		HitStopLeft = HitStopTime * 0.6f;
		Beast->ReceiveHit(CreatureDamage, BeastPoint, Char);
		if (FleshHitSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, FleshHitSound, BeastPoint, 0.9f, FMath::FRandRange(0.92f, 1.08f));
		}
		if (BloodFX.IsValid())
		{
			const FVector Out = (Char->GetActorLocation() - BeastPoint).GetSafeNormal2D() * 0.5f + FVector(0.f, 0.f, 0.6f);
			AAyDebrisBurst::Spawn(GetWorld(), BloodFX, BeastPoint, Out.GetSafeNormal(), FVector(4.f));
		}
		Char->AddCameraKick(-0.7f, FMath::FRandRange(-0.6f, 0.6f), 0.4f);
		return;
	}
	if (!bTree)
	{
		return;
	}

	AAyFellingTree* Tree = Target.Felling.Get();
	if (!Tree)
	{
		UInstancedStaticMeshComponent* Comp = Target.Component.Get();
		FTransform Xf;
		if (!Comp || !Comp->GetInstanceTransform(Target.Instance, Xf, true))
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Tree = GetWorld()->SpawnActor<AAyFellingTree>(AAyFellingTree::StaticClass(), FTransform(Xf.GetLocation()), Params);
		if (!Tree)
		{
			return;
		}
		Tree->Init(Trees[Target.DefIndex], FX, Xf, Char);
		Comp->RemoveInstance(Target.Instance);
		ActiveTrees.Add(Tree);
	}

	bHit = true;
	HitStopLeft = HitStopTime;
	Tree->ReceiveChop(Target.HitPoint, Char->GetActorLocation());
	Char->AddCameraKick(-0.9f, FMath::FRandRange(-0.4f, 0.4f), 0.6f);
	ActiveTrees.RemoveAll([](const TWeakObjectPtr<AAyFellingTree>& W) { return !W.IsValid() || !W->IsStanding(); });
}

FTransform UAyAxeComponent::EvaluateTrack(const TArray<FAyAxeSwingKey>& Keys, float Time, const FTransform& StartOverride, bool bUseStart) const
{
	auto KeyXf = [&](int32 i)
	{
		return (i == 0 && bUseStart) ? StartOverride : FTransform(Keys[i].Rotation, Keys[i].Location);
	};
	if (Keys.Num() == 0)
	{
		return FTransform::Identity;
	}
	if (Time <= Keys[0].Time)
	{
		return KeyXf(0);
	}
	for (int32 i = 1; i < Keys.Num(); ++i)
	{
		if (Time <= Keys[i].Time)
		{
			const float Span = FMath::Max(Keys[i].Time - Keys[i - 1].Time, UE_KINDA_SMALL_NUMBER);
			const float A = ApplyEase(Keys[i].Ease, FMath::Clamp((Time - Keys[i - 1].Time) / Span, 0.f, 1.f));
			const FTransform From = KeyXf(i - 1);
			const FTransform To = KeyXf(i);
			return FTransform(FQuat::Slerp(From.GetRotation(), To.GetRotation(), A), FMath::Lerp(From.GetLocation(), To.GetLocation(), A));
		}
	}
	return KeyXf(Keys.Num() - 1);
}

void UAyAxeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AAyWorldCharacter* Char = GetCharacter();
	if (!bEquipped || !ViewModel || !Char)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaTime, 0.05f);
	IdleTime += Dt;
	EquipAlpha = FMath::Min(EquipAlpha + Dt / FMath::Max(EquipTime, 0.05f), 1.f);

	TreeRefreshTimer -= Dt;
	if (bChopsTrees && TreeRefreshTimer <= 0.f)
	{
		TreeRefreshTimer = 3.f;
		RefreshTreeComponents();
	}
	TargetQueryTimer -= Dt;
	if (bChopsTrees && TargetQueryTimer <= 0.f && !bSwinging)
	{
		TargetQueryTimer = 0.1f;
		FAyTreeTarget Unused;
		bTreeInReach = FindTarget(Unused);
	}

	FTransform Pose = FTransform::Identity;
	if (bSwinging)
	{
		if (bHit)
		{
			if (HitStopLeft > 0.f)
			{
				HitStopLeft -= Dt;
				const float V = FMath::Sin(HitStopLeft * 160.f) * 0.8f;
				Pose = ImpactPose * FTransform(FRotator(V, 0.f, 0.f));
			}
			else
			{
				RecoilTime += Dt;
				Pose = EvaluateTrack(RecoilKeys, RecoilTime, ImpactPose, true);
				if (RecoilKeys.Num() == 0 || RecoilTime >= RecoilKeys.Last().Time)
				{
					bSwinging = false;
				}
			}
		}
		else
		{
			SwingTime += Dt;
			if (!bImpactResolved && SwingTime >= ImpactTime)
			{
				ImpactPose = EvaluateTrack(SwingKeys, ImpactTime, FTransform::Identity, false);
				ResolveImpact();
			}
			Pose = bHit ? ImpactPose : EvaluateTrack(SwingKeys, SwingTime, FTransform::Identity, false);
			if (!bHit && SwingTime >= SwingKeys.Last().Time)
			{
				bSwinging = false;
			}
		}
	}

	const UCharacterMovementComponent* Move = Char->GetCharacterMovement();
	const float Speed = Char->GetVelocity().Size2D();
	const bool bGround = Move && Move->IsMovingOnGround();
	BobWeight = FMath::FInterpTo(BobWeight, bGround ? FMath::Clamp(Speed / 440.f, 0.f, 1.3f) : 0.f, Dt, 5.f);
	BobPhase = FMath::Fmod(BobPhase + Dt * 2.f * UE_PI * Speed / 165.f, 2.f * UE_PI);
	SprintBlend = FMath::FInterpTo(SprintBlend, (Char->IsSprinting() && Speed > 500.f && !bSwinging) ? 1.f : 0.f, Dt, 6.f);

	const FRotator Control = Char->GetControlRotation();
	const FRotator Delta = (Control - LastControlRotation).GetNormalized();
	LastControlRotation = Control;
	const FVector2D LookRate = Dt > 0.f ? FVector2D(Delta.Yaw, Delta.Pitch) / Dt : FVector2D::ZeroVector;
	const FVector2D LagTarget = (-LookRate * LookSway).ClampAxes(-6.f, 6.f);
	LookLag = FMath::Vector2DInterpTo(LookLag, LagTarget, Dt, 9.f);

	const float Breath = FMath::Sin(IdleTime * 1.7f);
	FVector Loc = HoldLocation
		+ FVector(0.f, WalkBob * 0.6f * BobWeight * FMath::Sin(BobPhase), -WalkBob * BobWeight * FMath::Abs(FMath::Cos(BobPhase)) + 0.25f * Breath)
		+ SprintLocation * SprintBlend
		+ FVector(0.f, LookLag.X * 0.35f, LookLag.Y * 0.35f);
	FRotator Rot = HoldRotation + SprintRotation * SprintBlend + FRotator(LookLag.Y * 0.6f + 0.3f * Breath, LookLag.X, -LookLag.X * 0.5f);

	const float E = 1.f - FMath::Pow(1.f - EquipAlpha, 3.f);
	Loc += FVector(-6.f, 4.f, -38.f) * (1.f - E);
	Rot += FRotator(-35.f, 0.f, 15.f) * (1.f - E);

	FQuat GripRot = Pose.GetRotation() * Rot.Quaternion();
	const FVector HandLoc = Loc + Pose.GetLocation();
	if (bAimForearmAtElbow)
	{
		const FVector Elbow = ElbowLocation + (HandLoc - HoldLocation) * ElbowFollow;
		const FVector ForearmTarget = (Elbow - HandLoc).GetSafeNormal();
		const FVector HandleWanted = GripRot.RotateVector(GripHandleDir.GetSafeNormal());
		const FVector Fg = GripForearmDir.GetSafeNormal();
		const FQuat FromGrip = FRotationMatrix::MakeFromXZ(Fg, GripHandleDir.GetSafeNormal()).ToQuat();
		const FQuat ToCamera = FRotationMatrix::MakeFromXZ(ForearmTarget, HandleWanted).ToQuat();
		GripRot = ToCamera * FromGrip.Inverse();
	}
	const FTransform Grip(GripRot, HandLoc);
	ViewModel->SetRelativeTransform(MeshOffset * Grip);
}
