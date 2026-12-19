#include "Disaster/AyDisasterDirector.h"
#include "Disaster/AyTornado.h"
#include "Disaster/AyMeteor.h"
#include "Disaster/AyLightning.h"
#include "Disaster/AyTsunami.h"
#include "Disaster/AyWeatherDirector.h"
#include "Build/AyTerrainSubsystem.h"
#include "Chop/AyDebrisBurst.h"
#include "Wildlife/AyCreature.h"
#include "AyWorldCharacter.h"
#include "AyWorld.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace AyDisasterLocal
{
	constexpr float GridCell = 2000.f;
	constexpr int32 MaxFlyers = 360;
	constexpr int32 MaxFires = 2600;
	constexpr int32 MaxDecals = 700;
	constexpr int32 NumFireLights = 16;

	FIntPoint CellOf(const FVector& P) { return FIntPoint(FMath::FloorToInt(P.X / GridCell), FMath::FloorToInt(P.Y / GridCell)); }

	bool IsTreeMesh(const UStaticMesh* Mesh, bool& bOutMass)
	{
		const FString N = Mesh->GetName();
		bOutMass = N.Contains(TEXT("TreeMass"));
		static const TCHAR* Keys[] = { TEXT("Tree"), TEXT("Epicea"), TEXT("Hetre"), TEXT("Meleze"), TEXT("Larch"), TEXT("Pine"),
			TEXT("Palm"), TEXT("Spruce"), TEXT("Birch"), TEXT("Sapin"), TEXT("Conifer"), TEXT("Fir_"), TEXT("Oak") };
		for (const TCHAR* K : Keys)
		{
			if (N.Contains(K))
			{
				return Mesh->GetBounds().BoxExtent.Z * 2.f > 250.f;
			}
		}
		return false;
	}

	FTransform Hidden(const FTransform& Xf)
	{
		return FTransform(Xf.GetRotation(), Xf.GetLocation() - FVector(0.f, 0.f, 5000.f), FVector(0.001f));
	}
}
using namespace AyDisasterLocal;

AAyDisasterDirector::AAyDisasterDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

AAyDisasterDirector* AAyDisasterDirector::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || World->bIsTearingDown)
	{
		return nullptr;
	}
	for (TActorIterator<AAyDisasterDirector> It(World); It; ++It)
	{
		return *It;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	return World->SpawnActor<AAyDisasterDirector>(AAyDisasterDirector::StaticClass(), FTransform::Identity, P);
}

UInstancedStaticMeshComponent* AAyDisasterDirector::MakeISM(UStaticMesh* Mesh, UMaterialInterface* Mat, int32 NumCustom, bool bShadow)
{
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
	C->SetStaticMesh(Mesh);
	if (Mat) { C->SetMaterial(0, Mat); }
	C->SetMobility(EComponentMobility::Movable);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(bShadow);
	C->NumCustomDataFloats = NumCustom;
	C->SetupAttachment(RootComponent);
	C->SetAbsolute(true, true, true);
	C->RegisterComponent();
	return C;
}

void AAyDisasterDirector::BeginPlay()
{
	Super::BeginPlay();
	FlameISM = MakeISM(AyFX::Mesh(TEXT("SM_FlameCards")), AyFX::Material(TEXT("M_Flame")), 4, false);
	SmokeISM = MakeISM(AyFX::Shape(TEXT("Sphere")), AyFX::Material(TEXT("M_Smoke")), 4, false);
	CharredISM = MakeISM(AyFX::Mesh(TEXT("SM_CharredTrunk")), AyFX::Material(TEXT("M_Charred")), 2, true);
	for (int32 i = 0; i < NumFireLights; ++i)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetMobility(EComponentMobility::Movable);
		L->SetupAttachment(RootComponent);
		L->SetAbsolute(true, true, true);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetAttenuationRadius(4500.f);
		L->SetLightColor(FLinearColor(1.f, 0.38f, 0.1f), true);
		L->SetCastShadows(i < 4);
		L->SetVisibility(false);
		L->RegisterComponent();
		FireLights.Add(L);
	}
	auto Loop2D = [this](const TCHAR* Name)
	{
		UAudioComponent* A = NewObject<UAudioComponent>(this);
		A->SetSound(AyFX::Sound(Name));
		A->bAutoActivate = false;
		A->bAllowSpatialization = false;
		A->SetupAttachment(RootComponent);
		A->RegisterComponent();
		return A;
	};
	FireAudio = Loop2D(TEXT("S_Fire_Loop"));
	LaserAudio = Loop2D(TEXT("S_Laser_Loop"));
	LaserBurnAudio = Loop2D(TEXT("S_Laser_Burn_Loop"));

	auto Beam = [this](UStaticMesh* Mesh, const TCHAR* Mat)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(Mesh);
		C->SetMaterial(0, AyFX::Material(Mat));
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetupAttachment(RootComponent);
		C->SetAbsolute(true, true, true);
		C->SetVisibility(false);
		C->RegisterComponent();
		return C;
	};
	BeamCore = Beam(AyFX::Shape(TEXT("Cylinder")), TEXT("M_LaserCore"));
	BeamGlow = Beam(AyFX::Shape(TEXT("Cylinder")), TEXT("M_LaserGlow"));
	BeamImpact = Beam(AyFX::Shape(TEXT("Sphere")), TEXT("M_LaserGlow"));
	BeamLight = NewObject<UPointLightComponent>(this);
	BeamLight->SetMobility(EComponentMobility::Movable);
	BeamLight->SetupAttachment(RootComponent);
	BeamLight->SetAbsolute(true, true, true);
	BeamLight->SetIntensityUnits(ELightUnits::Candelas);
	BeamLight->SetLightColor(FLinearColor(1.f, 0.25f, 0.08f));
	BeamLight->SetAttenuationRadius(2500.f);
	BeamLight->SetCastShadows(false);
	BeamLight->SetVisibility(false);
	BeamLight->RegisterComponent();

	TargetRing = Beam(AyFX::Mesh(TEXT("SM_TargetRing")), TEXT("M_TargetRing"));
	TargetMID = UMaterialInstanceDynamic::Create(AyFX::Material(TEXT("M_TargetRing")), this);
	if (TargetMID) { TargetRing->SetMaterial(0, TargetMID); }
}

void AAyDisasterDirector::RefreshTrees(bool bForce)
{
	UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	if (!bForce && Now - TreesRefreshed < (Trees.Num() > 0 ? 30.f : 5.f))
	{
		return;
	}
	TreesRefreshed = Now;
	TArray<UInstancedStaticMeshComponent*> TreeComps;
	PlantComps.Reset();
	for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
	{
		UInstancedStaticMeshComponent* C = *It;
		if (C->GetWorld() != World || !C->IsRegistered() || C->GetInstanceCount() == 0 || !C->GetStaticMesh() || C->GetOwner() == this)
		{
			continue;
		}
		const AActor* CompOwner = C->GetOwner();
		if (CompOwner && (CompOwner->IsA<AAyDebrisBurst>() || CompOwner->GetClass()->GetName().Contains(TEXT("Terrain")) || CompOwner->GetClass()->GetName().Contains(TEXT("Build"))
			|| CompOwner->GetClass()->GetName().Contains(TEXT("Resource"))))
		{
			continue;
		}
		bool bMass = false;
		if (IsTreeMesh(C->GetStaticMesh(), bMass))
		{
			TreeComps.Add(C);
			continue;
		}
		const FBoxSphereBounds B = C->GetStaticMesh()->GetBounds();
		if (B.BoxExtent.Z * 2.f < 170.f && B.SphereRadius < 160.f)
		{
			PlantComps.Add(C);
		}
	}
	if (Fires.Num() > 0 || (!bForce && TreeComps.Num() == TreeCompCount && Trees.Num() > 0))
	{
		return;
	}
	TreeCompCount = TreeComps.Num();
	Trees.Reset();
	TreeGrid.Reset();
	TreeByInstance.Reset();
	for (UInstancedStaticMeshComponent* C : TreeComps)
	{
		bool bMass = false;
		IsTreeMesh(C->GetStaticMesh(), bMass);
		const float MeshH = C->GetStaticMesh()->GetBounds().GetBox().Max.Z;
		TMap<int32, int32>& ByIndex = TreeByInstance.FindOrAdd(C);
		const int32 N = C->GetInstanceCount();
		for (int32 i = 0; i < N; ++i)
		{
			FTransform Xf;
			if (!C->GetInstanceTransform(i, Xf, true) || AyFX::IsHiddenScale(Xf.GetScale3D()))
			{
				continue;
			}
			FAyTreeRef& T = Trees.AddDefaulted_GetRef();
			T.Comp = C;
			T.Index = i;
			T.Xf = Xf;
			T.Height = FMath::Max(MeshH * Xf.GetScale3D().Z, 300.f);
			T.bMass = bMass;
			const int32 Id = Trees.Num() - 1;
			TreeGrid.FindOrAdd(CellOf(Xf.GetLocation())).Add(Id);
			ByIndex.Add(i, Id);
		}
	}
	UE_LOG(LogAyWorld, Log, TEXT("Cataclysmes : %d arbres (%d composants), %d composants d'herbes"), Trees.Num(), TreeComps.Num(), PlantComps.Num());
}

void AAyDisasterDirector::QueryTrees(const FVector& Center, float Radius, TArray<int32>& Out)
{
	RefreshTrees();
	const FIntPoint A = CellOf(Center - FVector(Radius)), B = CellOf(Center + FVector(Radius));
	const float R2 = Radius * Radius;
	for (int32 Y = A.Y; Y <= B.Y; ++Y)
	{
		for (int32 X = A.X; X <= B.X; ++X)
		{
			if (const TArray<int32>* Cell = TreeGrid.Find(FIntPoint(X, Y)))
			{
				for (const int32 Id : *Cell)
				{
					const FAyTreeRef& T = Trees[Id];
					if (!T.bGone && FVector::DistSquared2D(T.Xf.GetLocation(), Center) < R2 && T.Comp.IsValid())
					{
						Out.Add(Id);
					}
				}
			}
		}
	}
}

FAyFlyer* AAyDisasterDirector::TakeTree(int32 I, EAyFlyerMode Mode)
{
	if (!Trees.IsValidIndex(I) || Trees[I].bGone)
	{
		return nullptr;
	}
	FAyTreeRef& T = Trees[I];
	T.bGone = true;
	UInstancedStaticMeshComponent* C = T.Comp.Get();
	if (!C)
	{
		return nullptr;
	}
	C->UpdateInstanceTransform(T.Index, Hidden(T.Xf), true, true, true);
	if (T.bMass || Mode == EAyFlyerMode::Rest)
	{
		return nullptr;
	}
	FAyFlyer* F = AddFlyer(C->GetStaticMesh(), nullptr, T.Xf, Mode, FVector::ZeroVector);
	if (F)
	{
		F->bTree = true;
		F->CenterOffset = FVector(0.f, 0.f, T.Height * 0.45f);
		F->Pos = T.Xf.GetLocation() + T.Xf.GetRotation().RotateVector(F->CenterOffset);
		F->Radius = FMath::Clamp(T.Height * 0.06f, 30.f, 160.f);
		for (int32 m = 0; m < C->GetNumMaterials(); ++m)
		{
			F->Comp->SetMaterial(m, C->GetMaterial(m));
		}
	}
	return F;
}

void AAyDisasterDirector::ClearPlants(const FVector& Center, float Radius)
{
	PendingPlants.Add(FVector4(Center.X, Center.Y, Center.Z, Radius));
}

void AAyDisasterDirector::TickPlants()
{
	int32 Budget = 10;
	while (PendingPlants.Num() > 0 && Budget-- > 0)
	{
		const FVector4 Q = PendingPlants[0];
		PendingPlants.RemoveAt(0, EAllowShrinking::No);
		const FVector C3(Q.X, Q.Y, Q.Z);
		const float R = Q.W;
		for (UInstancedStaticMeshComponent* C : PlantComps)
		{
			if (!C || !C->IsRegistered())
			{
				continue;
			}
			const FBox B = C->Bounds.GetBox();
			if (C3.X + R < B.Min.X || C3.X - R > B.Max.X || C3.Y + R < B.Min.Y || C3.Y - R > B.Max.Y)
			{
				continue;
			}
			const TArray<int32> Hits = C->GetInstancesOverlappingSphere(C3, R * 1.3f, true);
			for (const int32 Idx : Hits)
			{
				FTransform T;
				if (C->GetInstanceTransform(Idx, T, true) && !AyFX::IsHiddenScale(T.GetScale3D())
					&& FVector::Dist2D(T.GetLocation(), C3) < R)
				{
					C->UpdateInstanceTransform(Idx, Hidden(T), true, false, true);
					DirtyComps.Add(C);
				}
			}
		}
	}
	for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& W : DirtyComps)
	{
		if (UInstancedStaticMeshComponent* C = W.Get()) { C->MarkRenderStateDirty(); }
	}
	DirtyComps.Reset();
}

bool AAyDisasterDirector::GroundZ(const FVector2D& XY, float& OutZ) const
{
	if (const UAyTerrainSubsystem* T = UAyTerrainSubsystem::Get(this))
	{
		if (T->GetSurfaceHeight(XY, OutZ))
		{
			return true;
		}
		if (T->SampleLandscape(XY, OutZ))
		{
			return true;
		}
	}
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(AyDisasterGround), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(XY, 600000.f), FVector(XY, -600000.f), ECC_WorldStatic, Q))
	{
		OutZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

void AAyDisasterDirector::ShakePlayer(const FVector& At, float Strength, float Range)
{
	AAyWorldCharacter* Char = Cast<AAyWorldCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Char)
	{
		return;
	}
	const float K = Strength * FMath::Clamp(1.f - FVector::Dist(Char->GetActorLocation(), At) / Range, 0.f, 1.f);
	if (K < 0.03f)
	{
		return;
	}
	for (int32 i = 0; i < 10; ++i)
	{
		const float Amp = K * (1.f - i / 10.f);
		FTimerHandle H;
		TWeakObjectPtr<AAyWorldCharacter> Weak(Char);
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Weak, Amp]()
		{
			if (AAyWorldCharacter* C = Weak.Get())
			{
				C->AddCameraKick(FMath::FRandRange(-2.5f, 2.5f) * Amp, FMath::FRandRange(-3.f, 3.f) * Amp, 6.f * Amp);
			}
		}), 0.01f + i * 0.09f, false);
	}
}

FAyFlyer* AAyDisasterDirector::AddFlyer(UStaticMesh* Mesh, UMaterialInterface* Material, const FTransform& Xf, EAyFlyerMode Mode, const FVector& Velocity)
{
	if (!Mesh)
	{
		return nullptr;
	}
	if (Flyers.Num() >= MaxFlyers)
	{
		int32 Oldest = INDEX_NONE;
		float Age = -1.f;
		for (int32 i = 0; i < Flyers.Num(); ++i)
		{
			if (Flyers[i].Mode == EAyFlyerMode::Rest && Flyers[i].RestAge > Age) { Age = Flyers[i].RestAge; Oldest = i; }
		}
		if (Oldest == INDEX_NONE)
		{
			return nullptr;
		}
		if (Flyers[Oldest].Comp) { Flyers[Oldest].Comp->SetVisibility(false); FlyerPool.Add(Flyers[Oldest].Comp); }
		Flyers.RemoveAtSwap(Oldest);
	}
	UStaticMeshComponent* C = FlyerPool.Num() > 0 ? FlyerPool.Pop().Get() : nullptr;
	if (!C)
	{
		C = NewObject<UStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(RootComponent);
		C->SetAbsolute(true, true, true);
		C->RegisterComponent();
	}
	C->SetStaticMesh(Mesh);
	C->EmptyOverrideMaterials();
	if (Material) { C->SetMaterial(0, Material); }
	C->SetWorldTransform(Xf);
	C->SetVisibility(true);
	FAyFlyer& F = Flyers.AddDefaulted_GetRef();
	F.Comp = C;
	F.Mode = Mode;
	F.Pos = Xf.GetLocation();
	F.Rot = Xf.GetRotation();
	F.Vel = Velocity;
	F.Pivot = Xf.GetLocation();
	F.Radius = Mesh->GetBounds().SphereRadius * Xf.GetScale3D().GetMax() * 0.4f;
	F.Spin = FMath::VRand() * FMath::FRandRange(0.5f, 2.5f);
	return &F;
}

FAyFlyer* AAyDisasterDirector::AddCreatureFlyer(AAyCreature* Creature, EAyFlyerMode Mode, const FVector& Velocity)
{
	if (!Creature || Creature->IsDead() || Flyers.Num() >= MaxFlyers)
	{
		return nullptr;
	}
	for (const FAyFlyer& F : Flyers)
	{
		if (F.Actor == Creature) { return nullptr; }
	}
	Creature->SetActorTickEnabled(false);
	FAyFlyer& F = Flyers.AddDefaulted_GetRef();
	F.Actor = Creature;
	F.Mode = Mode;
	F.Pos = Creature->GetActorLocation();
	F.Rot = Creature->GetActorQuat();
	F.Vel = Velocity;
	F.Radius = 60.f;
	F.Spin = FMath::VRand() * FMath::FRandRange(1.f, 3.f);
	return &F;
}

int32 AAyDisasterDirector::CountTornadoFlyers(const AAyTornado* Tornado) const
{
	int32 N = 0;
	for (const FAyFlyer& F : Flyers) { N += (F.Mode == EAyFlyerMode::Orbit && F.Tornado.Get() == Tornado) ? 1 : 0; }
	return N;
}

void AAyDisasterDirector::ReleaseTornado(const AAyTornado* Tornado)
{
	for (FAyFlyer& F : Flyers)
	{
		if (F.Mode == EAyFlyerMode::Orbit && F.Tornado.Get() == Tornado)
		{
			F.Mode = EAyFlyerMode::Ballistic;
			F.Tornado = nullptr;
		}
	}
}

void AAyDisasterDirector::TickFlyers(float Dt)
{
	const float Now = GetWorld()->GetTimeSeconds();
	for (int32 i = Flyers.Num() - 1; i >= 0; --i)
	{
		FAyFlyer& F = Flyers[i];
		F.Age += Dt;
		AActor* Beast = F.Actor.Get();
		if (!F.Comp && !Beast)
		{
			Flyers.RemoveAtSwap(i);
			continue;
		}
		FQuat DrawRot = F.Rot;
		FVector DrawPos;
		switch (F.Mode)
		{
		case EAyFlyerMode::Orbit:
		{
			AAyTornado* T = F.Tornado.Get();
			if (!T || T->IsDissipating() && FMath::FRand() < Dt * 0.8f)
			{
				F.Mode = EAyFlyerMode::Ballistic;
				break;
			}
			F.OrbitHeight += F.OrbitClimb * Dt;
			const float WantR = T->GetRadiusAt(F.OrbitHeight) * (0.45f + 0.35f * FMath::Frac(F.Spin.X * 7.31f));
			F.OrbitRadius = FMath::FInterpTo(F.OrbitRadius, WantR, Dt, 0.8f);
			F.OrbitAngle += T->GetSwirlSpeed() / FMath::Max(F.OrbitRadius, 800.f) * Dt;
			const FVector Axis = T->GetAxisAt(F.OrbitHeight);
			const FVector NewPos = Axis + FVector(FMath::Cos(F.OrbitAngle), FMath::Sin(F.OrbitAngle), 0.f) * F.OrbitRadius;
			F.Vel = (NewPos - F.Pos) / FMath::Max(Dt, 0.001f);
			F.Pos = NewPos;
			F.Rot = FQuat(F.Spin.GetSafeNormal(), F.Spin.Size() * Dt) * F.Rot;
			if (F.OrbitHeight > F.ReleaseHeight)
			{
				const FVector Out = (F.Pos - Axis).GetSafeNormal2D();
				F.Vel = F.Vel.GetClampedToMaxSize(6000.f) + Out * FMath::FRandRange(1500.f, 3500.f);
				F.Mode = EAyFlyerMode::Ballistic;
			}
			break;
		}
		case EAyFlyerMode::Ballistic:
		{
			F.Vel.Z -= 980.f * Dt;
			F.Vel *= FMath::Exp(-0.12f * Dt);
			F.Pos += F.Vel * Dt;
			F.Rot = FQuat(F.Spin.GetSafeNormal(), F.Spin.Size() * Dt) * F.Rot;
			float G = 0.f;
			const bool bG = GroundZ(FVector2D(F.Pos), G);
			if (F.Pos.Z < FloodZ && (!bG || FloodZ > G + 100.f) && IsFlooded(F.Pos))
			{
				F.Mode = EAyFlyerMode::Float;
				F.Vel *= 0.3f;
				break;
			}
			if (bG && F.Pos.Z - F.Radius < G)
			{
				F.Mode = EAyFlyerMode::Rest;
				F.RestAge = 0.f;
				F.Pos.Z = G + F.Radius;
				if (F.bTree)
				{
					FVector Dir = F.Rot.GetUpVector().GetSafeNormal2D();
					if (Dir.IsNearlyZero()) { Dir = FVector(1.f, 0.f, 0.f); }
					F.Rot = FRotationMatrix::MakeFromZX(Dir, FVector::UpVector).ToQuat();
				}
				if (Beast)
				{
					if (AAyCreature* Cr = Cast<AAyCreature>(Beast))
					{
						Cr->SetActorTickEnabled(true);
						Cr->SetActorLocation(FVector(F.Pos.X, F.Pos.Y, G));
						Cr->ReceiveHit(100000.f, F.Pos, nullptr);
					}
					F.Actor = nullptr;
					Flyers.RemoveAtSwap(i);
					continue;
				}
			}
			break;
		}
		case EAyFlyerMode::Topple:
		{
			F.ToppleRate += (2.2f * FMath::Sin(F.ToppleAngle) + 0.35f) * Dt;
			F.ToppleAngle += F.ToppleRate * Dt;
			if (F.ToppleAngle >= 1.47f)
			{
				F.ToppleAngle = 1.47f;
				F.Rot = FQuat(F.ToppleAxis, F.ToppleAngle) * F.Rot;
				F.Pos = F.Pivot + F.Rot.RotateVector(F.CenterOffset);
				F.Mode = EAyFlyerMode::Rest;
				F.RestAge = 0.f;
				DrawRot = F.Rot;
				break;
			}
			DrawRot = FQuat(F.ToppleAxis, F.ToppleAngle) * F.Rot;
			F.Pos = F.Pivot + DrawRot.RotateVector(F.CenterOffset);
			break;
		}
		case EAyFlyerMode::Float:
		{
			if (FloodZ < -1e8f || (!IsFlooded(F.Pos) && F.Age > 2.f && FVector::DotProduct(F.Pos - FloodFront, FloodDir) > 3000.f))
			{
				F.Mode = EAyFlyerMode::Ballistic;
				break;
			}
			const FVector WantV = FloodCurrent * (0.55f + 0.4f * FMath::Frac(F.Spin.Y * 3.7f));
			F.Vel = FMath::VInterpTo(F.Vel, WantV, Dt, 0.6f);
			F.Pos += F.Vel * Dt;
			F.Pos.Z = FMath::FInterpTo(F.Pos.Z, FloodZ - F.Radius * 0.35f + 25.f * FMath::Sin(Now * 1.3f + i), Dt, 2.f);
			if (F.bTree)
			{
				FVector Dir = F.Rot.GetUpVector().GetSafeNormal2D();
				if (Dir.IsNearlyZero()) { Dir = FVector(1.f, 0.f, 0.f); }
				const FQuat Flat = FRotationMatrix::MakeFromZX(Dir, FVector::UpVector).ToQuat();
				F.Rot = FQuat::Slerp(F.Rot, FQuat(FVector::UpVector, 0.15f * Dt) * Flat, FMath::Min(1.f, Dt * 1.5f));
			}
			else
			{
				F.Rot = FQuat(F.Spin.GetSafeNormal(), 0.2f * Dt) * F.Rot;
			}
			float G = 0.f;
			if (GroundZ(FVector2D(F.Pos), G) && G > F.Pos.Z - F.Radius)
			{
				F.Mode = EAyFlyerMode::Rest;
				F.RestAge = 0.f;
				F.Pos.Z = G + F.Radius;
			}
			break;
		}
		case EAyFlyerMode::Rest:
		{
			F.RestAge += Dt;
			if (F.Pos.Z < FloodZ - 50.f && IsFlooded(F.Pos))
			{
				F.Mode = EAyFlyerMode::Float;
				break;
			}
			if (F.RestAge > 150.f)
			{
				F.Pos.Z -= 40.f * Dt;
				if (F.RestAge > 156.f)
				{
					if (F.Comp) { F.Comp->SetVisibility(false); FlyerPool.Add(F.Comp); }
					Flyers.RemoveAtSwap(i);
					continue;
				}
			}
			break;
		}
		}
		if (!Flyers.IsValidIndex(i))
		{
			continue;
		}
		FAyFlyer& G = Flyers[i];
		if (G.Mode != EAyFlyerMode::Topple)
		{
			DrawRot = G.Rot;
		}
		DrawPos = G.Pos - DrawRot.RotateVector(G.CenterOffset);
		if (G.Comp)
		{
			G.Comp->SetWorldLocationAndRotation(DrawPos, DrawRot, false, nullptr, ETeleportType::TeleportPhysics);
			if (G.Glow > 0.f)
			{
				G.Glow = FMath::Max(0.f, G.Glow - Dt * 0.025f);
				G.Comp->SetScalarParameterValueOnMaterials(TEXT("Heat"), G.Glow);
			}
		}
		else if (AActor* A = G.Actor.Get())
		{
			A->SetActorLocationAndRotation(G.Pos, G.Rot, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

int32 AAyDisasterDirector::AllocInstance(UInstancedStaticMeshComponent* ISM, TArray<int32>& Free, const FTransform& Xf, const TArray<float>& Data)
{
	int32 Idx;
	if (Free.Num() > 0)
	{
		Idx = Free.Pop(EAllowShrinking::No);
		ISM->UpdateInstanceTransform(Idx, Xf, true, false, true);
	}
	else
	{
		Idx = ISM->AddInstance(Xf, true);
	}
	ISM->SetCustomData(Idx, Data, false);
	ISM->MarkRenderStateDirty();
	return Idx;
}

void AAyDisasterDirector::FreeInstance(UInstancedStaticMeshComponent* ISM, TArray<int32>& Free, int32 Index)
{
	if (Index == INDEX_NONE)
	{
		return;
	}
	ISM->UpdateInstanceTransform(Index, FTransform(FQuat::Identity, FVector(0.f, 0.f, -100000.f), FVector(0.001f)), true, false, true);
	ISM->MarkRenderStateDirty();
	Free.Add(Index);
}

void AAyDisasterDirector::Ignite(const FVector& Center, float Radius, int32 MaxTrees, bool bGroundFire)
{
	TArray<int32> Ids;
	QueryTrees(Center, Radius, Ids);
	Ids.Sort([this, &Center](int32 A, int32 B) { return FVector::DistSquared(Trees[A].Xf.GetLocation(), Center) < FVector::DistSquared(Trees[B].Xf.GetLocation(), Center); });
	const float Now = GetWorld()->GetTimeSeconds();
	int32 Lit = 0;
	for (const int32 Id : Ids)
	{
		FAyTreeRef& T = Trees[Id];
		if (T.bBurning || T.bGone || Fires.Num() >= MaxFires || Lit >= MaxTrees)
		{
			continue;
		}
		T.bBurning = true;
		FAyFireCell& Cell = Fires.AddDefaulted_GetRef();
		Cell.Base = T.Xf.GetLocation();
		Cell.Height = T.Height;
		Cell.Tree = Id;
		Cell.Start = Now + FMath::Min(FVector::Dist2D(Cell.Base, Center) / 6000.f, 4.f) * FMath::FRandRange(0.f, 1.f);
		Cell.Duration = FMath::FRandRange(15.f, 22.f);
		++Lit;
	}
	if (Lit == 0 && bGroundFire)
	{
		AddGroundFire(Center, FMath::Clamp(Radius * 0.25f, 300.f, 900.f), 25.f);
	}
}

void AAyDisasterDirector::AddGroundFire(const FVector& At, float Size, float Duration)
{
	if (Fires.Num() >= MaxFires)
	{
		return;
	}
	FAyFireCell& Cell = Fires.AddDefaulted_GetRef();
	Cell.Base = At;
	Cell.Height = Size;
	Cell.Start = GetWorld()->GetTimeSeconds();
	Cell.Duration = Duration;
	Cell.Tree = INDEX_NONE;
}

void AAyDisasterDirector::BurnTree(FAyFireCell& Cell)
{
	Cell.bCharred = true;
	if (!Trees.IsValidIndex(Cell.Tree))
	{
		return;
	}
	FAyTreeRef& T = Trees[Cell.Tree];
	if (UInstancedStaticMeshComponent* C = T.Comp.Get())
	{
		C->UpdateInstanceTransform(T.Index, Hidden(T.Xf), true, true, true);
	}
	T.bGone = true;
	if (T.bMass || !CharredISM)
	{
		return;
	}
	const float H = T.Height * FMath::FRandRange(0.55f, 0.8f);
	const float W = FMath::Clamp(T.Height / 1500.f, 0.6f, 1.8f);
	const FTransform Xf(FRotator(FMath::FRandRange(-4.f, 4.f), FMath::FRandRange(0.f, 360.f), FMath::FRandRange(-4.f, 4.f)),
		T.Xf.GetLocation() - FVector(0.f, 0.f, 20.f), FVector(W, W, H / 1000.f));
	const int32 Idx = CharredISM->AddInstance(Xf, true);
	CharredISM->SetCustomData(Idx, { (float)GetWorld()->GetTimeSeconds(), FMath::FRand() }, true);
}

void AAyDisasterDirector::Extinguish(float WaterZ)
{
	const float Now = GetWorld()->GetTimeSeconds();
	for (FAyFireCell& Cell : Fires)
	{
		if (Cell.Base.Z < WaterZ - 100.f && Now < Cell.Start + Cell.Duration - 1.f)
		{
			Cell.Duration = FMath::Max(Now - Cell.Start, 0.f) + 1.f;
			Cell.bSpread = true;
		}
	}
}

void AAyDisasterDirector::AddScorch(const FVector& At, float Size, float Glow, float Yaw, float Length)
{
	UMaterialInterface* Mat = AyFX::Material(TEXT("M_Scorch"));
	if (!Mat)
	{
		return;
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, this);
	MID->SetScalarParameterValue(TEXT("BurnTime"), GetWorld()->GetTimeSeconds());
	MID->SetScalarParameterValue(TEXT("Glow"), Glow);
	MID->SetScalarParameterValue(TEXT("Seed"), FMath::FRand());
	MID->SetScalarParameterValue(TEXT("Slit"), Length > 0.f ? 1.f : 0.f);
	const float A = Yaw >= 0.f ? Yaw : FMath::FRandRange(0.f, 360.f);
	const FVector Along = FRotator(0.f, A, 0.f).Vector();
	const FRotator Rot = FRotationMatrix::MakeFromXY(FVector(0.f, 0.f, -1.f), Along).Rotator();
	const float Half = Size * 0.5f;
	const FVector Extent(FMath::Max(Half, 800.f), Length > 0.f ? Length * 0.5f : Half, Half);
	UDecalComponent* D = UGameplayStatics::SpawnDecalAtLocation(this, MID, Extent, At, Rot, 0.f);
	if (!D)
	{
		return;
	}
	D->SetFadeScreenSize(0.f);
	D->SetSortOrder(Length > 0.f ? 2 : 1);
	Decals.Add(D);
	while (Decals.Num() > MaxDecals)
	{
		if (UDecalComponent* Old = Decals[0].Get()) { Old->DestroyComponent(); }
		Decals.RemoveAt(0);
	}
}

void AAyDisasterDirector::TickFires(float Dt)
{
	const float Now = GetWorld()->GetTimeSeconds();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	int32 SpreadBudget = 260;
	float Nearest = UE_BIG_NUMBER;
	int32 Active = 0;
	for (int32 i = Fires.Num() - 1; i >= 0; --i)
	{
		FAyFireCell& Cell = Fires[i];
		const float T = Now - Cell.Start;
		if (T < 0.f)
		{
			continue;
		}
		const bool bTree = Cell.Tree != INDEX_NONE;
		if (Cell.Flame == INDEX_NONE && T < Cell.Duration)
		{
			const float H = bTree ? Cell.Height * 1.05f : Cell.Height * 1.6f;
			const float W = bTree ? FMath::Max(Cell.Height * 0.42f, 350.f) : Cell.Height * 1.4f;
			const FTransform Xf(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Cell.Base - FVector(0.f, 0.f, 30.f), FVector(W / 100.f, W / 100.f, H / 100.f));
			Cell.Flame = AllocInstance(FlameISM, FreeFlames, Xf, { Cell.Start, Cell.Duration, FMath::FRand(), bTree ? 1.f : 0.f });
			if (bTree ? (i % 3) == 0 : true)
			{
				const float SH = bTree ? FMath::Max(Cell.Height * 1.2f, 1800.f) : Cell.Height * 2.2f;
				const FVector Off(FMath::FRandRange(-0.2f, 0.2f) * SH, FMath::FRandRange(-0.2f, 0.2f) * SH, (bTree ? Cell.Height : SH) * FMath::FRandRange(0.9f, 1.4f));
				const FTransform SXf(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Cell.Base + Off,
					FVector(SH * 0.5f / 50.f, SH * 0.5f / 50.f, SH * 0.4f / 50.f));
				Cell.Smoke = AllocInstance(SmokeISM, FreeSmoke, SXf, { Cell.Start, Cell.Duration + 25.f, FMath::FRand(), 0.f });
			}
			ClearPlants(Cell.Base, bTree ? 700.f : Cell.Height);
			if (bTree && (i % 5) == 0)
			{
				AddScorch(Cell.Base, FMath::Max(Cell.Height * 1.6f, 1600.f), 0.6f);
			}
		}
		if (!Cell.bSpread && T > (bTree ? 0.55f : 1.2f) && SpreadBudget > 0)
		{
			Cell.bSpread = true;
			--SpreadBudget;
			TArray<int32> Ids;
			QueryTrees(Cell.Base, 2200.f, Ids);
			for (const int32 Id : Ids)
			{
				FAyTreeRef& N = Trees[Id];
				if (N.bBurning || N.bGone || Fires.Num() >= MaxFires)
				{
					continue;
				}
				const float D = FVector::Dist2D(N.Xf.GetLocation(), Cell.Base);
				const float Up = FMath::Clamp((N.Xf.GetLocation().Z - Cell.Base.Z) / FMath::Max(D, 1.f), -0.5f, 1.f);
				const float P = (D < 1400.f ? 0.9f : 0.35f) * (1.f + 0.5f * Up);
				if (FMath::FRand() < P)
				{
					N.bBurning = true;
					FAyFireCell& New = Fires.AddDefaulted_GetRef();
					New.Base = N.Xf.GetLocation();
					New.Height = N.Height;
					New.Tree = Id;
					New.Start = Now + FMath::FRandRange(0.1f, 0.7f) * D / 1400.f;
					New.Duration = FMath::FRandRange(14.f, 22.f);
				}
			}
		}
		FAyFireCell& C = Fires[i];
		if (bTree && !C.bCharred && T > C.Duration * 0.5f)
		{
			BurnTree(C);
		}
		if (T >= C.Duration)
		{
			if (bTree && !C.bCharred) { BurnTree(C); }
			FreeInstance(FlameISM, FreeFlames, C.Flame);
			if (C.Smoke != INDEX_NONE) { SmokeExpiry.Add(TPair<float, int32>(C.Start + C.Duration + 25.f, C.Smoke)); }
			if (Trees.IsValidIndex(C.Tree)) { Trees[C.Tree].bBurning = false; }
			Fires.RemoveAtSwap(i);
			continue;
		}
		++Active;
		Nearest = FMath::Min(Nearest, FVector::Dist(Cam, C.Base));
	}
	for (int32 i = SmokeExpiry.Num() - 1; i >= 0; --i)
	{
		if (Now > SmokeExpiry[i].Key)
		{
			FreeInstance(SmokeISM, FreeSmoke, SmokeExpiry[i].Value);
			SmokeExpiry.RemoveAtSwap(i);
		}
	}

	LightTimer -= Dt;
	if (LightTimer <= 0.f)
	{
		LightTimer = 0.4f;
		TArray<int32> Order;
		for (int32 i = 0; i < Fires.Num(); ++i) { if (Now >= Fires[i].Start) { Order.Add(i); } }
		Order.Sort([this, &Cam](int32 A, int32 B) { return FVector::DistSquared(Fires[A].Base, Cam) < FVector::DistSquared(Fires[B].Base, Cam); });
		TArray<FVector> Picked;
		for (const int32 i : Order)
		{
			if (Picked.Num() >= FireLights.Num()) { break; }
			const FVector P = Fires[i].Base + FVector(0.f, 0.f, Fires[i].Height * 0.4f);
			if (Picked.ContainsByPredicate([&P](const FVector& Q) { return FVector::DistSquared(P, Q) < 3000.f * 3000.f; })) { continue; }
			Picked.Add(P);
		}
		for (int32 l = 0; l < FireLights.Num(); ++l)
		{
			UPointLightComponent* L = FireLights[l];
			const bool bOn = Picked.IsValidIndex(l);
			L->SetVisibility(bOn);
			if (bOn) { L->SetWorldLocation(Picked[l]); }
		}
	}
	for (int32 l = 0; l < FireLights.Num(); ++l)
	{
		if (FireLights[l]->IsVisible())
		{
			const float Flicker = 0.75f + 0.25f * FMath::Sin(Now * (9.f + l) + l * 1.7f) * FMath::Sin(Now * 4.3f + l);
			FireLights[l]->SetIntensity(45000.f * Flicker);
		}
	}
	if (AAyWeatherDirector* Weather = AAyWeatherDirector::Get(this))
	{
		Weather->SetSmokeHaze(FMath::Clamp(Active / 3000.f, 0.f, 0.3f));
	}
	if (FireAudio)
	{
		const float V = Active > 0 ? FMath::Clamp(1.f - (Nearest - 3000.f) / 150000.f, 0.f, 1.f) * FMath::Clamp(Active / 15.f, 0.25f, 1.f) : 0.f;
		if (V > 0.01f && !FireAudio->IsPlaying()) { FireAudio->Play(FMath::FRandRange(0.f, 5.f)); }
		FireAudio->SetVolumeMultiplier(V);
		if (V <= 0.01f && FireAudio->IsPlaying()) { FireAudio->Stop(); }
	}
}

void AAyDisasterDirector::SetLaserFiring(bool bFire)
{
	if (bFire && !bLaserEnabled)
	{
		return;
	}
	if (bFire && !bLaserFiring)
	{
		UGameplayStatics::PlaySound2D(this, AyFX::Sound(TEXT("S_Laser_Start")), 0.8f);
		bHasLastCut = false;
	}
	bLaserFiring = bFire;
}

void AAyDisasterDirector::LaserCut(const FVector& A, const FVector& B, float Dist, const FVector& BeamDir)
{
	UAyTerrainSubsystem* Terrain = UAyTerrainSubsystem::Get(this);
	const FVector2D A2(A), B2(B);
	const FVector2D Seg = B2 - A2;
	const float Len = Seg.Size();
	const FVector2D Dir = Len > 1.f ? Seg / Len : FVector2D(BeamDir).GetSafeNormal();
	const APawn* Shooter = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector2D Feet = Shooter ? FVector2D(Shooter->GetActorLocation()) : FVector2D(1e12f, 1e12f);
	if (Terrain && Dist < 23000.f && FVector2D::Distance(B2, Feet) > 700.f)
	{
		const float HW = 70.f + Dist * 0.0025f;
		const float Depth = 2600.f;
		const FVector2D Lo(FMath::Min(A2.X, B2.X) - HW * 1.6f, FMath::Min(A2.Y, B2.Y) - HW * 1.6f);
		const FVector2D Hi(FMath::Max(A2.X, B2.X) + HW * 1.6f, FMath::Max(A2.Y, B2.Y) + HW * 1.6f);
		Terrain->Sculpt(FBox2D(Lo, Hi), [&](const FVector2D& XY, float& OutCut, float& OutRaise)
		{
			const FVector2D AP = XY - A2;
			const float T = Len > 1.f ? FMath::Clamp(FVector2D::DotProduct(AP, Dir) / Len, 0.f, 1.f) : 0.f;
			const float D = FVector2D::Distance(XY, A2 + Seg * T);
			OutCut = Depth * FMath::Clamp((HW - D) / (HW * 0.35f), 0.f, 1.f) * (1.f - 0.25f * FMath::Square(D / HW));
			OutCut *= FMath::Clamp((FVector2D::Distance(XY, Feet) - 600.f) / 300.f, 0.f, 1.f);
			OutRaise = 0.f;
		}, EAyGround::Rock);
		Terrain->SetMaskFocus(B2, 300.f);
	}
	const float Scar = FMath::Max(300.f, Dist * 0.012f);
	ScarAccum += Len;
	if (ScarAccum >= Scar * 0.6f || !bHasLastCut)
	{
		ScarAccum = 0.f;
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
		AddScorch(B, Scar, 1.f, Yaw, FMath::Max(Scar * 1.4f, Len * 1.2f));
	}
	TArray<int32> Ids;
	QueryTrees(B, FMath::Max(Scar * 0.5f, 250.f), Ids);
	for (const int32 Id : Ids)
	{
		const FVector Foot = Trees[Id].Xf.GetLocation();
		const float H = Trees[Id].Height;
		if (FAyFlyer* F = TakeTree(Id, EAyFlyerMode::Topple))
		{
			FVector Fall = FVector(-Dir.Y, Dir.X, 0.f);
			if (FVector::DotProduct(Fall, Foot - A) < 0.f) { Fall = -Fall; }
			Fall = (Fall + FMath::VRand() * 0.3f).GetSafeNormal2D();
			F->ToppleAxis = FVector::CrossProduct(FVector::UpVector, Fall).GetSafeNormal();
			F->ToppleRate = 0.15f;
			F->Pivot = Foot + FVector(0.f, 0.f, 60.f);
			F->CenterOffset = FVector(0.f, 0.f, H * 0.45f);
		}
		if (FMath::FRand() < 0.5f) { AddGroundFire(Foot, 300.f, 14.f); }
	}
	ClearPlants(B, FMath::Max(Scar * 0.4f, 200.f));
	for (TActorIterator<AAyCreature> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && FVector::DistSquared(It->GetActorLocation(), B) < FMath::Square(FMath::Max(Scar * 0.5f, 400.f)))
		{
			It->ReceiveHit(5000.f, B, nullptr);
		}
	}
}

void AAyDisasterDirector::TickLaser(float Dt)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const bool bOn = bLaserFiring && Pawn && PC->PlayerCameraManager && !PC->bShowMouseCursor;
	LaserAlpha = FMath::FInterpTo(LaserAlpha, bOn ? 1.f : 0.f, Dt, bOn ? 18.f : 10.f);
	const bool bVisible = LaserAlpha > 0.02f && Pawn && PC->PlayerCameraManager;
	BeamCore->SetVisibility(bVisible);
	BeamGlow->SetVisibility(bVisible);
	if (LaserAudio)
	{
		if (bVisible && !LaserAudio->IsPlaying()) { LaserAudio->Play(); }
		LaserAudio->SetVolumeMultiplier(LaserAlpha * 0.7f);
		if (!bVisible && LaserAudio->IsPlaying()) { LaserAudio->Stop(); }
	}
	if (!bVisible)
	{
		BeamImpact->SetVisibility(false);
		BeamLight->SetVisibility(false);
		if (LaserBurnAudio && LaserBurnAudio->IsPlaying()) { LaserBurnAudio->Stop(); }
		bHasLastCut = false;
		return;
	}
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator CamRot = PC->PlayerCameraManager->GetCameraRotation();
	const FVector Fwd = CamRot.Vector();
	const FRotationMatrix M(CamRot);
	const FVector Emit = Cam + Fwd * 90.f + M.GetUnitAxis(EAxis::Y) * 32.f - M.GetUnitAxis(EAxis::Z) * 38.f;
	FHitResult Hit;
	bool bHit = false;
	const FVector End = Cam + Fwd * 1200000.f;
	if (UAyTerrainSubsystem* T = UAyTerrainSubsystem::Get(this))
	{
		T->TraceTerrain(Cam, End, Hit, Pawn);
		bHit = Hit.bBlockingHit;
	}
	else
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(AyLaser), false, Pawn);
		bHit = GetWorld()->LineTraceSingleByChannel(Hit, Cam, End, ECC_Visibility, Q);
	}
	const FVector Target = bHit ? Hit.ImpactPoint : End;
	const float Dist = FVector::Dist(Cam, Target);
	const FVector Beam = Target - Emit;
	const float Len = Beam.Size();
	const FQuat BeamRot = FRotationMatrix::MakeFromZ(Beam / FMath::Max(Len, 1.f)).ToQuat();
	const float Core = (1.2f + Dist * 0.00025f) * LaserAlpha;
	BeamCore->SetWorldTransform(FTransform(BeamRot, (Emit + Target) * 0.5f, FVector(Core / 50.f, Core / 50.f, Len / 100.f)));
	BeamGlow->SetWorldTransform(FTransform(BeamRot, (Emit + Target) * 0.5f, FVector(Core * 3.5f / 50.f, Core * 3.5f / 50.f, Len / 100.f)));
	BeamImpact->SetVisibility(bHit);
	BeamLight->SetVisibility(bHit);
	if (!bHit)
	{
		bHasLastCut = false;
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float ImpactR = (40.f + Dist * 0.002f) * (0.85f + 0.15f * FMath::Sin(Now * 40.f));
	BeamImpact->SetWorldTransform(FTransform(FQuat::Identity, Target, FVector(ImpactR / 50.f)));
	BeamLight->SetWorldLocation(Target + Hit.ImpactNormal * 80.f);
	BeamLight->SetIntensity(300000.f * LaserAlpha);
	BeamLight->SetAttenuationRadius(FMath::Clamp(1500.f + Dist * 0.05f, 1500.f, 20000.f));
	if (LaserBurnAudio)
	{
		if (!LaserBurnAudio->IsPlaying()) { LaserBurnAudio->Play(); }
		LaserBurnAudio->SetVolumeMultiplier(FMath::Clamp(1.f - Dist / 60000.f, 0.15f, 1.f));
	}
	LaserSparkTimer -= Dt;
	if (LaserSparkTimer <= 0.f && Dist < 40000.f)
	{
		LaserSparkTimer = 0.07f;
		static FAyDebrisParams Sparks;
		if (!Sparks.Mesh)
		{
			Sparks.Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/VFX/Chop/SM_FX_Cube.SM_FX_Cube"));
			Sparks.Material = AyFX::Material(TEXT("M_Spark"));
			Sparks.Count = 14;
			Sparks.Speed = FVector2D(500.f, 1600.f);
			Sparks.ConeAngle = 70.f;
			Sparks.ShapeScale = FVector(0.05f, 0.012f, 0.012f);
			Sparks.Size = FVector2D(0.6f, 1.4f);
			Sparks.Life = FVector2D(0.35f, 0.9f);
			Sparks.Drag = 1.2f;
			Sparks.Bounce = 0.4f;
			Sparks.FadeOut = 0.3f;
		}
		if (Sparks.Mesh && Sparks.Material)
		{
			AAyDebrisBurst::Spawn(GetWorld(), Sparks, Target + Hit.ImpactNormal * 10.f, Hit.ImpactNormal, FVector(20.f));
		}
	}
	if (!bHasLastCut || FVector::Dist(LastCut, Target) > FMath::Max(8000.f, Dist * 0.15f))
	{
		LaserCut(Target, Target, Dist, Fwd);
		LastCut = Target;
		bHasLastCut = true;
		return;
	}
	const float Step = FMath::Max(400.f, Dist * 0.004f);
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(FVector::Dist(LastCut, Target) / Step), 1, 10);
	FVector From = LastCut;
	const FVector To = LastCut + (Target - LastCut).GetClampedToMaxSize(Step * Steps);
	for (int32 s = 1; s <= Steps; ++s)
	{
		const FVector P = FMath::Lerp(LastCut, To, (float)s / Steps);
		if (FVector::Dist(From, P) > 30.f || s == Steps)
		{
			LaserCut(From, P, Dist, Fwd);
			From = P;
		}
	}
	LastCut = To;
}

bool AAyDisasterDirector::GetAimPoint(FVector& OutPoint, FVector& OutNormal) const
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	const FVector End = Cam + PC->PlayerCameraManager->GetCameraRotation().Vector() * 1200000.f;
	FHitResult Hit;
	if (const UAyTerrainSubsystem* T = UAyTerrainSubsystem::Get(this))
	{
		T->TraceTerrain(Cam, End, Hit, PC->GetPawn());
	}
	else
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(AyAim), false, PC->GetPawn());
		GetWorld()->LineTraceSingleByChannel(Hit, Cam, End, ECC_Visibility, Q);
	}
	if (!Hit.bBlockingHit)
	{
		return false;
	}
	OutPoint = Hit.ImpactPoint;
	OutNormal = Hit.ImpactNormal;
	return true;
}

void AAyDisasterDirector::Arm(EAyDisaster Disaster)
{
	Armed = Disaster;
}

bool AAyDisasterDirector::ConsumeClick()
{
	if (Armed == EAyDisaster::None)
	{
		return false;
	}
	const EAyDisaster D = Armed;
	Armed = EAyDisaster::None;
	Launch(D);
	return true;
}

void AAyDisasterDirector::Launch(EAyDisaster Disaster)
{
	UWorld* World = GetWorld();
	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	const FVector Fwd = PC->PlayerCameraManager->GetCameraRotation().Vector();
	FVector P, N;
	const bool bAim = GetAimPoint(P, N);
	RefreshTrees();
	switch (Disaster)
	{
	case EAyDisaster::Tornado:
		AAyTornado::Spawn(World, bAim ? P : Cam + Fwd.GetSafeNormal2D() * 150000.f);
		break;
	case EAyDisaster::Meteor:
		if (bAim) { AAyMeteor::Spawn(World, P, Cam); }
		break;
	case EAyDisaster::Lightning:
		if (bAim)
		{
			AAyLightning::Strike(World, P, true, 1.3f);
			for (int32 k = 1; k <= 2; ++k)
			{
				const FVector Off = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal() * FMath::FRandRange(1500.f, 4500.f);
				TWeakObjectPtr<UWorld> WW(World);
				const FVector At = P + Off;
				FTimerHandle H;
				World->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([WW, At]()
				{
					if (UWorld* W2 = WW.Get())
					{
						FHitResult Hit;
						FCollisionQueryParams Q(SCENE_QUERY_STAT(AyBolt2), false);
						if (W2->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 50000.f), At - FVector(0, 0, 50000.f), ECC_Visibility, Q))
						{
							AAyLightning::Strike(W2, Hit.ImpactPoint, true, 0.9f);
						}
					}
				}), 0.45f * k + FMath::FRandRange(0.f, 0.3f), false);
			}
		}
		break;
	case EAyDisaster::Tsunami:
		AAyTsunami::Spawn(World, Cam, Fwd);
		break;
	default:
		break;
	}
}

void AAyDisasterDirector::CalmAll()
{
	UWorld* World = GetWorld();
	for (TActorIterator<AAyTornado> It(World); It; ++It) { It->Dissipate(); }
	for (TActorIterator<AAyMeteor> It(World); It; ++It) { It->Cool(); }
	for (TActorIterator<AAyTsunami> It(World); It; ++It) { It->Drain(); }
	const float Now = World->GetTimeSeconds();
	for (FAyFireCell& Cell : Fires)
	{
		Cell.bSpread = true;
		Cell.Duration = FMath::Min(Cell.Duration, FMath::Max(Now - Cell.Start, 0.f) + FMath::FRandRange(1.f, 3.f));
		if (Cell.Start > Now) { Cell.Start = Now; Cell.Duration = 0.5f; }
	}
	Armed = EAyDisaster::None;
}

int32 AAyDisasterDirector::RepairTerrain()
{
	UAyTerrainSubsystem* T = UAyTerrainSubsystem::Get(this);
	return T ? T->RepairDisasterDamage() : 0;
}

void AAyDisasterDirector::KeepPlayerAboveGround()
{
	ACharacter* Char = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (!Char)
	{
		return;
	}
	const FVector P = Char->GetActorLocation();
	float G;
	if (GroundZ(FVector2D(P), G) && P.Z < G - 250.f && !(FloodZ > -1e8f && IsFlooded(P) && P.Z > FloodZ - 3000.f))
	{
		Char->SetActorLocation(FVector(P.X, P.Y, G + 200.f), false, nullptr, ETeleportType::TeleportPhysics);
		Char->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		UE_LOG(LogAyWorld, Warning, TEXT("Cataclysmes : joueur passé sous le sol, remis en surface"));
	}
}

void AAyDisasterDirector::TickAim(float Dt)
{
	FVector P, N;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const bool bShow = Armed != EAyDisaster::None && Armed != EAyDisaster::Tsunami && PC && !PC->bShowMouseCursor && GetAimPoint(P, N);
	TargetRing->SetVisibility(bShow);
	if (!bShow)
	{
		return;
	}
	const float Dist = FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), P);
	const float R = FMath::Max(Armed == EAyDisaster::Meteor ? 3500.f : Armed == EAyDisaster::Tornado ? 3000.f : 800.f, Dist * 0.025f);
	TargetRing->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(N).ToQuat(), P + N * 40.f, FVector(R / 100.f, R / 100.f, 1.f)));
	if (TargetMID)
	{
		const FLinearColor Col = Armed == EAyDisaster::Tornado ? FLinearColor(0.6f, 0.75f, 1.f)
			: Armed == EAyDisaster::Meteor ? FLinearColor(1.f, 0.35f, 0.05f) : FLinearColor(0.75f, 0.7f, 1.f);
		TargetMID->SetVectorParameterValue(TEXT("Color"), Col);
	}
}

void AAyDisasterDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	static TWeakObjectPtr<UMaterialParameterCollection> MPC;
	if (!MPC.IsValid())
	{
		MPC = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/VFX/Disaster/MPC_Disaster.MPC_Disaster"));
	}
	if (MPC.IsValid())
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, MPC.Get(), TEXT("Now"), GetWorld()->GetTimeSeconds());
	}
	TickAim(Dt);
	TickLaser(Dt);
	TickFlyers(Dt);
	TickFires(Dt);
	TickPlants();
	KeepPlayerAboveGround();
}
