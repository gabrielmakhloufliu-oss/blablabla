#include "Disaster/AyMeteor.h"
#include "Disaster/AyDisasterDirector.h"
#include "Disaster/AyDisasterTypes.h"
#include "Disaster/AyWeatherDirector.h"
#include "Build/AyTerrainSubsystem.h"
#include "Wildlife/AyCreature.h"
#include "AyWorldCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"

AAyMeteor::AAyMeteor()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

AAyMeteor* AAyMeteor::Spawn(UWorld* World, const FVector& InTarget, const FVector& Viewer)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	P.bDeferConstruction = true;
	AAyMeteor* M = World->SpawnActor<AAyMeteor>(AAyMeteor::StaticClass(), FTransform(InTarget), P);
	if (!M)
	{
		return nullptr;
	}
	const FVector Fwd = (InTarget - Viewer).GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Fwd) * (FMath::RandBool() ? 1.f : -1.f);
	const FVector Horiz = (Side * 0.85f + Fwd * 0.5f).GetSafeNormal();
	M->Target = InTarget;
	M->Start = InTarget + Horiz * 420000.f + FVector(0.f, 0.f, 330000.f);
	M->Dir = (InTarget - M->Start).GetSafeNormal();
	UGameplayStatics::FinishSpawningActor(M, FTransform(M->Start));
	return M;
}

UStaticMeshComponent* AAyMeteor::MakeMesh(UStaticMesh* Mesh, UMaterialInterface* Mat, TObjectPtr<UMaterialInstanceDynamic>* OutMID)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(Mesh);
	C->SetMobility(EComponentMobility::Movable);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->SetupAttachment(RootComponent);
	C->SetAbsolute(true, true, true);
	C->RegisterComponent();
	if (Mat)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, this);
		C->SetMaterial(0, MID);
		if (OutMID) { *OutMID = MID; }
	}
	Keep.Add(C);
	return C;
}

void AAyMeteor::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* Sphere = AyFX::Shape(TEXT("Sphere"));
	Core = MakeMesh(Sphere, AyFX::Material(TEXT("M_Fireball")), nullptr);
	Halo = MakeMesh(Sphere, AyFX::Material(TEXT("M_MeteorGlow")), nullptr);
	Trail = MakeMesh(AyFX::Mesh(TEXT("SM_MeteorTrail")), AyFX::Material(TEXT("M_MeteorTrail")), nullptr);
	Light = NewObject<UPointLightComponent>(this);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetupAttachment(RootComponent);
	Light->SetAbsolute(true, true, true);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(4.0e8f);
	Light->SetAttenuationRadius(300000.f);
	Light->SetLightColor(FLinearColor(1.f, 0.55f, 0.25f));
	Light->SetCastShadows(true);
	Light->RegisterComponent();
	AyFX::PlayDistant(this, AyFX::Sound(TEXT("S_Meteor_Incoming")), Target, 1.f, 200000.f, 2500000.f, false);
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(this))
	{
		D->GroundZ(FVector2D(Target), GroundZ);
	}
	else
	{
		GroundZ = Target.Z;
	}
	CarveSeed = FMath::Rand();
}

void AAyMeteor::AddPuff(const FVector& At, float Size, float Life, float Rise, float Dark)
{
	TObjectPtr<UMaterialInstanceDynamic> MID;
	UStaticMeshComponent* C = MakeMesh(AyFX::Shape(TEXT("Sphere")), AyFX::Material(TEXT("M_SmokePuff")), &MID);
	if (MID)
	{
		MID->SetScalarParameterValue(TEXT("Dark"), Dark);
		MID->SetScalarParameterValue(TEXT("Displace"), Size * 0.3f);
		MID->SetScalarParameterValue(TEXT("Seed"), FMath::FRand());
	}
	C->SetWorldTransform(FTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), At, FVector(Size / 50.f)));
	FPuff P;
	P.Comp = C;
	P.MID = MID;
	P.Pos = At;
	P.Size = Size;
	P.Age = 0.f;
	P.Life = Life;
	P.Rise = Rise;
	Puffs.Add(P);
}

void AAyMeteor::Impact()
{
	UWorld* World = GetWorld();
	const FVector C(Target.X, Target.Y, GroundZ);
	ImpactAge = 0.f;
	SetActorLocation(C);
	Core->SetVisibility(false);
	Halo->SetVisibility(false);
	Trail->SetVisibility(false);
	Light->SetWorldLocation(C + FVector(0.f, 0.f, 2000.f));
	Light->SetIntensity(3.0e9f);
	Light->SetAttenuationRadius(500000.f);

	UStaticMesh* Sphere = AyFX::Shape(TEXT("Sphere"));
	Fireball = MakeMesh(Sphere, AyFX::Material(TEXT("M_Fireball")), &FireballMID);
	Fireball->SetWorldLocation(C);
	Shock = MakeMesh(AyFX::Mesh(TEXT("SM_ShockRing")), AyFX::Material(TEXT("M_Shockwave")), &ShockMID);
	Shock->SetWorldLocation(C + FVector(0.f, 0.f, 300.f));
	Lava = MakeMesh(AyFX::Mesh(TEXT("SM_LavaPool")), AyFX::Material(TEXT("M_Lava")), &LavaMID);
	const float LavaZ = GroundZ - CraterDepth * 0.72f;
	Lava->SetWorldTransform(FTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), FVector(C.X, C.Y, LavaZ), FVector(CraterRadius * 0.62f / 100.f, CraterRadius * 0.62f / 100.f, 1.f)));
	Lava->SetCastShadow(false);
	LavaLight = NewObject<UPointLightComponent>(this);
	LavaLight->SetMobility(EComponentMobility::Movable);
	LavaLight->SetupAttachment(RootComponent);
	LavaLight->SetAbsolute(true, true, true);
	LavaLight->SetWorldLocation(FVector(C.X, C.Y, LavaZ + 800.f));
	LavaLight->SetIntensityUnits(ELightUnits::Candelas);
	LavaLight->SetIntensity(1.5e6f);
	LavaLight->SetAttenuationRadius(9000.f);
	LavaLight->SetLightColor(FLinearColor(1.f, 0.3f, 0.06f));
	LavaLight->SetCastShadows(false);
	LavaLight->RegisterComponent();
	LavaAudio = NewObject<UAudioComponent>(this);
	LavaAudio->SetSound(AyFX::Sound(TEXT("S_Lava_Loop")));
	LavaAudio->bAllowSpatialization = false;
	LavaAudio->bAutoActivate = false;
	LavaAudio->SetupAttachment(RootComponent);
	LavaAudio->RegisterComponent();
	LavaAudio->Play();
	LavaAudio->SetVolumeMultiplier(0.f);

	for (int32 i = 0; i < 7; ++i)
	{
		const FVector Off = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f) * 2500.f;
		AddPuff(C + Off + FVector(0.f, 0.f, 2500.f + i * 1800.f), FMath::FRandRange(3500.f, 6000.f) * (1.f + i * 0.12f), FMath::FRandRange(25.f, 40.f), FMath::FRandRange(900.f, 1800.f), 0.85f);
	}
	for (int32 i = 0; i < 10; ++i)
	{
		const float A = i / 10.f * 2.f * PI;
		AddPuff(C + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * 5500.f + FVector(0.f, 0.f, 600.f), FMath::FRandRange(2500.f, 4000.f), FMath::FRandRange(14.f, 24.f), 120.f, 0.6f);
	}

	const float Outer = CraterRadius * 1.7f;
	for (float Y = -Outer; Y < Outer; Y += 1600.f)
	{
		for (float X = -Outer; X < Outer; X += 1600.f)
		{
			CarveTiles.Add(FBox2D(FVector2D(C.X + X, C.Y + Y), FVector2D(C.X + X + 1600.f, C.Y + Y + 1600.f)));
		}
	}
	CarveTiles.Sort([&C](const FBox2D& A, const FBox2D& B) { return FVector2D::DistSquared(A.GetCenter(), FVector2D(C)) < FVector2D::DistSquared(B.GetCenter(), FVector2D(C)); });
	if (UAyTerrainSubsystem* T = UAyTerrainSubsystem::Get(this))
	{
		T->SetMaskFocus(FVector2D(C), 900.f);
	}

	AAyDisasterDirector* D = AAyDisasterDirector::Get(this);
	if (D)
	{
		D->AddScorch(C, CraterRadius * 8.f, 1.f);
		for (int32 i = 0; i < 8; ++i)
		{
			const FVector Off = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal() * FMath::FRandRange(CraterRadius * 2.f, CraterRadius * 5.f);
			D->AddScorch(C + Off, FMath::FRandRange(3000.f, 7000.f), 0.6f);
		}
		TArray<int32> Ids;
		D->QueryTrees(C, CraterRadius * 4.5f, Ids);
		for (const int32 Id : Ids)
		{
			const FVector Foot = D->GetTree(Id).Xf.GetLocation();
			const float Dist = FVector::Dist2D(Foot, C);
			if (Dist < CraterRadius * 1.3f)
			{
				D->TakeTree(Id, EAyFlyerMode::Rest);
				continue;
			}
			if (FAyFlyer* F = D->TakeTree(Id, EAyFlyerMode::Ballistic))
			{
				const FVector Out = (Foot - C).GetSafeNormal2D();
				const float K = 1.f - Dist / (CraterRadius * 4.5f);
				F->Vel = Out * FMath::Lerp(1500.f, 7000.f, K) + FVector(0.f, 0.f, FMath::Lerp(800.f, 5000.f, K));
				F->Spin = FVector::CrossProduct(FVector::UpVector, Out) * FMath::FRandRange(1.f, 3.f);
			}
		}
		D->Ignite(C, CraterRadius * 8.f, 700, false);
		D->ClearPlants(C, CraterRadius * 3.f);
		D->ClearPlants(C + FVector(CraterRadius * 3.f, 0.f, 0.f), CraterRadius * 2.f);
		D->ClearPlants(C - FVector(CraterRadius * 3.f, 0.f, 0.f), CraterRadius * 2.f);
		D->ClearPlants(C + FVector(0.f, CraterRadius * 3.f, 0.f), CraterRadius * 2.f);
		D->ClearPlants(C - FVector(0.f, CraterRadius * 3.f, 0.f), CraterRadius * 2.f);
		for (int32 i = 0; i < 26; ++i)
		{
			const FVector Off = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal() * FMath::FRandRange(CraterRadius * 1.3f, CraterRadius * 5.f);
			float Z;
			if (D->GroundZ(FVector2D(C + Off), Z))
			{
				D->AddGroundFire(FVector(C.X + Off.X, C.Y + Off.Y, Z), FMath::FRandRange(400.f, 900.f), FMath::FRandRange(25.f, 60.f));
			}
		}
		static const TCHAR* Rocks[] = { TEXT("/Game/Environment/Rocks/SM_Rock_Angular.SM_Rock_Angular"), TEXT("/Game/Environment/Rocks/SM_Rock_Rounded.SM_Rock_Rounded"),
			TEXT("/Game/Environment/Rocks/SM_Rock_Slab.SM_Rock_Slab") };
		for (int32 i = 0; i < 36; ++i)
		{
			UStaticMesh* Rock = LoadObject<UStaticMesh>(nullptr, Rocks[i % 3]);
			const FVector V = (FMath::VRand() * FVector(1.f, 1.f, 0.f) + FVector(0.f, 0.f, FMath::FRandRange(0.8f, 1.8f))).GetSafeNormal() * FMath::FRandRange(2500.f, 9000.f);
			const float S = FMath::FRandRange(0.12f, 0.45f);
			if (FAyFlyer* F = D->AddFlyer(Rock, AyFX::Material(TEXT("M_LavaRock")), FTransform(FMath::VRand().Rotation(), C + FVector(0.f, 0.f, 600.f), FVector(S)), EAyFlyerMode::Ballistic, V))
			{
				F->Glow = 1.f;
				F->Comp->SetScalarParameterValueOnMaterials(TEXT("Heat"), 1.f);
			}
		}
		for (TActorIterator<AAyCreature> It(World); It; ++It)
		{
			const FVector Rel = It->GetActorLocation() - C;
			const float Dist = Rel.Size2D();
			if (!It->IsDead() && Dist < CraterRadius * 9.f)
			{
				const float K = 1.f - Dist / (CraterRadius * 9.f);
				D->AddCreatureFlyer(*It, EAyFlyerMode::Ballistic, Rel.GetSafeNormal2D() * 6000.f * K + FVector(0.f, 0.f, 3500.f * K + 400.f));
			}
		}
	}
	if (AAyWeatherDirector* W = AAyWeatherDirector::Get(this))
	{
		W->Flash(1.f);
		W->AddHaze(0.04f);
	}
	AyFX::PlayDistant(this, AyFX::Sound(TEXT("S_Meteor_Impact")), C, 1.f, 120000.f, 3000000.f, true);
	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const float Dist = FVector::Dist(Pawn->GetActorLocation(), C);
		const float Delay = Dist / 34300.f;
		TWeakObjectPtr<AAyMeteor> Weak(this);
		const FVector CC = C;
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Weak, CC, Dist]()
		{
			AAyMeteor* M = Weak.Get();
			if (!M) { return; }
			if (AAyDisasterDirector* D2 = AAyDisasterDirector::Get(M)) { D2->ShakePlayer(CC, 1.f, 400000.f); }
			if (AAyWorldCharacter* Ch = Cast<AAyWorldCharacter>(UGameplayStatics::GetPlayerPawn(M, 0)))
			{
				if (Dist < 40000.f)
				{
					const float K = 1.f - Dist / 40000.f;
					Ch->SuppressFallDamage(15.f);
					Ch->LaunchCharacter((Ch->GetActorLocation() - CC).GetSafeNormal2D() * 3000.f * K + FVector(0.f, 0.f, 900.f * K), true, true);
				}
			}
		}), FMath::Max(Delay, 0.01f), false);
	}
}

void AAyMeteor::TickCarve()
{
	UAyTerrainSubsystem* T = UAyTerrainSubsystem::Get(this);
	if (!T || CarveTiles.Num() == 0)
	{
		return;
	}
	const FVector2D C(Target);
	const float R = CraterRadius, Depth = CraterDepth;
	const int32 Seed = CarveSeed;
	for (int32 n = 0; n < 2 && CarveTiles.Num() > 0; ++n)
	{
		const FBox2D Tile = CarveTiles[0];
		CarveTiles.RemoveAt(0);
		T->Sculpt(Tile, [&](const FVector2D& XY, float& OutCut, float& OutRaise)
		{
			const FVector2D Rel = XY - C;
			const float A = FMath::Atan2(Rel.Y, Rel.X);
			const float Lobes = 1.f + 0.08f * FMath::Sin(A * 5.f + Seed) + 0.05f * FMath::Sin(A * 11.f + Seed * 0.3f);
			const float D = Rel.Size() / (R * Lobes);
			OutCut = D < 1.f ? Depth * (1.f - D * D) * (0.92f + 0.08f * FMath::Sin(XY.X * 0.01f + XY.Y * 0.013f)) : 0.f;
			OutRaise = (D > 0.85f && D < 1.8f) ? Depth * 0.22f * FMath::Exp(-FMath::Square((D - 1.08f) / 0.22f)) : 0.f;
		}, EAyGround::Gravel);
	}
}

void AAyMeteor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	Age += Dt;
	if (ImpactAge < 0.f)
	{
		const float T = FMath::Clamp(Age / FlightTime, 0.f, 1.f);
		const float S = FMath::Pow(T, 1.35f);
		const FVector P = FMath::Lerp(Start, FVector(Target.X, Target.Y, GroundZ), S);
		SetActorLocation(P);
		const float Flick = 0.9f + 0.1f * FMath::Sin(Age * 50.f);
		Core->SetWorldTransform(FTransform(FQuat::Identity, P, FVector(1400.f / 50.f * Flick)));
		Halo->SetWorldTransform(FTransform(FQuat::Identity, P, FVector(5000.f / 50.f * Flick)));
		const float TrailLen = 60000.f * FMath::Min(1.f, Age * 1.5f);
		Trail->SetWorldTransform(FTransform(FRotationMatrix::MakeFromX(Dir).ToQuat(), P, FVector(TrailLen / 100.f, 2600.f / 50.f, 2600.f / 50.f)));
		Light->SetWorldLocation(P);
		PuffTimer -= Dt;
		if (PuffTimer <= 0.f)
		{
			PuffTimer = 0.12f;
			AddPuff(P - Dir * 2500.f, FMath::FRandRange(1500.f, 2500.f), FMath::FRandRange(10.f, 16.f), 50.f, 0.5f);
		}
		if (T >= 1.f)
		{
			Impact();
		}
	}
	else
	{
		ImpactAge += Dt;
		const float FB = FMath::Min(ImpactAge / 1.1f, 1.f);
		const float FR = 9500.f * FMath::Pow(FB, 0.45f) * (1.f + ImpactAge * 0.04f);
		Fireball->SetWorldTransform(FTransform(FQuat::Identity, FVector(Target.X, Target.Y, GroundZ + FR * 0.3f + ImpactAge * 700.f), FVector(FR / 50.f, FR / 50.f, FR * 0.8f / 50.f)));
		if (FireballMID)
		{
			FireballMID->SetScalarParameterValue(TEXT("Displace"), FR * 0.12f);
			FireballMID->SetScalarParameterValue(TEXT("Heat"), FMath::Clamp(1.f - ImpactAge / 9.f, 0.f, 1.f));
			FireballMID->SetScalarParameterValue(TEXT("Fade"), FMath::Clamp(1.f - (ImpactAge - 8.f) / 10.f, 0.f, 1.f));
		}
		Fireball->SetVisibility(ImpactAge < 18.f);
		const float SR = 60000.f * FMath::Min(ImpactAge / 2.5f, 1.f);
		Shock->SetWorldScale3D(FVector(SR / 100.f, SR / 100.f, FMath::Max(SR / 6000.f, 1.f)));
		if (ShockMID) { ShockMID->SetScalarParameterValue(TEXT("Fade"), FMath::Clamp(1.f - ImpactAge / 2.6f, 0.f, 1.f)); }
		Shock->SetVisibility(ImpactAge < 2.6f);
		Light->SetIntensity(3.0e9f * FMath::Exp(-ImpactAge * 2.2f));
		Light->SetVisibility(ImpactAge < 6.f);
		TickCarve();
		Heat = FMath::Max(0.f, Heat - CoolRate * Dt);
		if (LavaMID) { LavaMID->SetScalarParameterValue(TEXT("Heat"), Heat); }
		if (LavaLight) { LavaLight->SetIntensity(1.5e6f * Heat * (0.85f + 0.15f * FMath::Sin(ImpactAge * 3.1f))); }
		if (LavaAudio)
		{
			APlayerController* PC = GetWorld()->GetFirstPlayerController();
			const float D = PC && PC->PlayerCameraManager ? FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), Target) : 1e9f;
			LavaAudio->SetVolumeMultiplier(Heat * FMath::Clamp(1.f - D / 20000.f, 0.f, 1.f));
		}
		if (AAyDisasterDirector* D = AAyDisasterDirector::Get(this))
		{
			if (D->FloodZ > GroundZ - CraterDepth && D->IsFlooded(Target)) { Cool(); }
		}
	}
	for (int32 i = Puffs.Num() - 1; i >= 0; --i)
	{
		FPuff& P = Puffs[i];
		P.Age += Dt;
		const float K = P.Age / P.Life;
		if (K >= 1.f)
		{
			if (P.Comp) { P.Comp->DestroyComponent(); Keep.Remove(P.Comp); }
			Puffs.RemoveAtSwap(i);
			continue;
		}
		P.Pos.Z += P.Rise * Dt * (1.f - K * 0.6f);
		const float S = P.Size * (1.f + K * 1.8f);
		P.Comp->SetWorldLocation(P.Pos);
		P.Comp->SetWorldScale3D(FVector(S / 50.f));
		if (P.MID)
		{
			P.MID->SetScalarParameterValue(TEXT("Fade"), FMath::Min(K * 6.f, 1.f) * (1.f - K));
			P.MID->SetScalarParameterValue(TEXT("Displace"), S * 0.3f);
		}
	}
	if (ImpactAge > 20.f && Heat <= 0.f && Puffs.Num() == 0 && CarveTiles.Num() == 0)
	{
		SetActorTickEnabled(false);
		if (LavaLight) { LavaLight->SetVisibility(false); }
		if (LavaAudio) { LavaAudio->Stop(); }
	}
}
