#include "Disaster/AyTsunami.h"
#include "Disaster/AyDisasterDirector.h"
#include "Disaster/AyDisasterTypes.h"
#include "Wildlife/AyCreature.h"
#include "AyWorldCharacter.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"

AAyTsunami::AAyTsunami()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

AAyTsunami* AAyTsunami::Spawn(UWorld* World, const FVector& Viewer, const FVector& ViewDir)
{
	for (TActorIterator<AAyTsunami> It(World); It; ++It)
	{
		It->Destroy();
	}
	FVector Fwd = ViewDir.GetSafeNormal2D();
	if (Fwd.IsNearlyZero()) { Fwd = FVector(1.f, 0.f, 0.f); }
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(World))
	{
		float Here = Viewer.Z;
		D->GroundZ(FVector2D(Viewer), Here);
		float Best = UE_BIG_NUMBER;
		FVector BestDir = Fwd;
		for (int32 k = 0; k < 16; ++k)
		{
			const FVector Dir = Fwd.RotateAngleAxis(k * 22.5f, FVector::UpVector);
			float Sum = 0.f;
			int32 N = 0;
			for (float R = 30000.f; R <= 200000.f; R += 34000.f)
			{
				float Z;
				if (D->GroundZ(FVector2D(Viewer + Dir * R), Z)) { Sum += FMath::Max(Z - Here, 0.f); ++N; }
			}
			if (N == 0) { continue; }
			const float Angle = FMath::Abs(FMath::FindDeltaAngleDegrees(0.f, k * 22.5f));
			const float Cost = Sum / N + Angle * 40.f;
			if (Cost < Best) { Best = Cost; BestDir = Dir; }
		}
		Fwd = BestDir;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	P.bDeferConstruction = true;
	AAyTsunami* T = World->SpawnActor<AAyTsunami>(AAyTsunami::StaticClass(), FTransform(Viewer), P);
	if (!T)
	{
		return nullptr;
	}
	T->Dir = -Fwd;
	T->Front = Viewer + Fwd * 180000.f;
	T->Origin = T->Front + Fwd * 300000.f;
	float G = Viewer.Z - 170.f;
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(World)) { D->GroundZ(FVector2D(Viewer), G); }
	T->Level = G + T->FloodRise;
	UGameplayStatics::FinishSpawningActor(T, FTransform(Viewer));
	return T;
}

void AAyTsunami::BeginPlay()
{
	Super::BeginPlay();
	auto Make = [this](UStaticMesh* Mesh, UMaterialInterface* Mat, TObjectPtr<UMaterialInstanceDynamic>* OutMID)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(Mesh);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetupAttachment(RootComponent);
		C->SetAbsolute(true, true, true);
		C->SetBoundsScale(1.5f);
		C->RegisterComponent();
		if (Mat)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, this);
			C->SetMaterial(0, MID);
			if (OutMID) { *OutMID = MID; }
		}
		return C;
	};
	Wave = Make(AyFX::Mesh(TEXT("SM_TsunamiWave")), AyFX::Material(TEXT("M_TsunamiWave")), &WaveMID);
	Wave->SetCastShadow(true);
	Spray = Make(AyFX::Shape(TEXT("Sphere")), AyFX::Material(TEXT("M_DustCloud")), &SprayMID);
	if (SprayMID)
	{
		SprayMID->SetScalarParameterValue(TEXT("Water"), 1.f);
		SprayMID->SetScalarParameterValue(TEXT("Fade"), 1.f);
	}
	Flood = Make(AyFX::Shape(TEXT("Plane")), AyFX::Material(TEXT("M_FloodWater")), nullptr);
	auto Audio = [this](const TCHAR* Name)
	{
		UAudioComponent* A = NewObject<UAudioComponent>(this);
		A->SetSound(AyFX::Sound(Name));
		A->bAllowSpatialization = false;
		A->bAutoActivate = false;
		A->SetupAttachment(RootComponent);
		A->RegisterComponent();
		return A;
	};
	Roar = Audio(TEXT("S_Tsunami_Roar"));
	Roar->Play();
	Roar->SetVolumeMultiplier(0.2f);
	FlowAudio = Audio(TEXT("S_Flood_Loop"));
}

void AAyTsunami::EndPlay(const EEndPlayReason::Type Reason)
{
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(this))
	{
		D->FloodZ = -UE_BIG_NUMBER;
		D->FloodDir = FVector::ZeroVector;
		D->FloodCurrent = FVector::ZeroVector;
	}
	if (bSwimming)
	{
		if (ACharacter* C = UGameplayStatics::GetPlayerCharacter(this, 0)) { C->GetCharacterMovement()->SetMovementMode(MOVE_Falling); }
	}
	if (AAyWorldCharacter* Char = Cast<AAyWorldCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		if (UCameraComponent* Cam = Char->GetFirstPersonCameraComponent())
		{
			Cam->PostProcessSettings.bOverride_SceneColorTint = false;
			Cam->PostProcessSettings.bOverride_VignetteIntensity = false;
		}
	}
	Super::EndPlay(Reason);
}

void AAyTsunami::Sweep()
{
	AAyDisasterDirector* D = AAyDisasterDirector::Get(this);
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!D || WaveFade < 0.5f)
	{
		return;
	}
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Dir);
	const FVector Band = Front - Dir * Depth * 0.25f;
	const float Surface = Level - DrainOffset;
	int32 Floating = 0;
	for (float S = -Width * 0.5f; S <= Width * 0.5f; S += 6000.f)
	{
		const FVector P = Band + Side * S;
		if (Pawn && FVector::Dist2D(P, Pawn->GetActorLocation()) > 500000.f)
		{
			continue;
		}
		TArray<int32> Ids;
		D->QueryTrees(P, 4500.f, Ids);
		for (const int32 Id : Ids)
		{
			if (D->GetTree(Id).Xf.GetLocation().Z > Surface + Crest * 0.4f)
			{
				continue;
			}
			const bool bFloat = (Id % 3) == 0 && Floating < 25;
			if (FAyFlyer* F = D->TakeTree(Id, bFloat ? EAyFlyerMode::Float : EAyFlyerMode::Rest))
			{
				++Floating;
				F->Vel = Dir * Speed * 0.8f;
				F->Spin = FMath::VRand();
			}
		}
	}
	for (TActorIterator<AAyCreature> It(GetWorld()); It; ++It)
	{
		const FVector L = It->GetActorLocation();
		const float Ahead = FVector::DotProduct(L - Front, Dir);
		if (!It->IsDead() && Ahead < 0.f && Ahead > -Depth && L.Z < Surface + Crest * 0.4f)
		{
			It->ReceiveHit(100000.f, L, nullptr);
		}
	}
	D->Extinguish(Surface);
}

void AAyTsunami::UpdatePlayer(float Dt)
{
	AAyWorldCharacter* Char = Cast<AAyWorldCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	AAyDisasterDirector* D = AAyDisasterDirector::Get(this);
	if (!Char || !D)
	{
		return;
	}
	UCharacterMovementComponent* Move = Char->GetCharacterMovement();
	const FVector Loc = Char->GetActorLocation();
	const float Surface = Level - DrainOffset;
	const float Ahead = FVector::DotProduct(Loc - Front, Dir);
	if (!bHitPlayer && Ahead < 0.f)
	{
		bHitPlayer = true;
		PassedAt = Age;
		if (Loc.Z < Surface + Crest * 0.8f)
		{
			Char->SuppressFallDamage(30.f);
			Char->LaunchCharacter(Dir * 4200.f + FVector(0.f, 0.f, 1600.f), true, true);
			D->ShakePlayer(Loc, 1.f, 10000.f);
			UGameplayStatics::PlaySound2D(this, AyFX::Sound(TEXT("S_Tsunami_Crash")), 1.f);
		}
	}
	const float HalfH = Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Feet = Loc.Z - HalfH;
	const bool bInFlood = D->IsFlooded(Loc);
	if (bInFlood && Feet < Surface - 140.f)
	{
		if (!bSwimming || Move->MovementMode != MOVE_Flying)
		{
			Move->SetMovementMode(MOVE_Flying);
			bSwimming = true;
		}
		const float WantZ = Surface - HalfH * 0.35f;
		Move->Velocity.Z = FMath::Clamp((WantZ - Loc.Z) * 2.5f, -500.f, 700.f);
		Move->Velocity += (D->FloodCurrent * 0.5f - FVector(Move->Velocity.X, Move->Velocity.Y, 0.f) * 0.2f) * Dt;
		Char->SuppressFallDamage(5.f);
	}
	else if (bSwimming)
	{
		bSwimming = false;
		Move->SetMovementMode(MOVE_Falling);
	}
	if (UCameraComponent* Cam = Char->GetFirstPersonCameraComponent())
	{
		const bool bUnder = bInFlood && Cam->GetComponentLocation().Z < Surface;
		Cam->PostProcessSettings.bOverride_SceneColorTint = bUnder;
		Cam->PostProcessSettings.SceneColorTint = FLinearColor(0.22f, 0.5f, 0.55f);
		Cam->PostProcessSettings.bOverride_VignetteIntensity = bUnder;
		Cam->PostProcessSettings.VignetteIntensity = 0.9f;
	}
	if (FlowAudio)
	{
		const float V = bInFlood ? FMath::Clamp(1.f - FMath::Abs(Loc.Z - Surface) / 4000.f, 0.f, 1.f) * 0.8f : 0.f;
		if (V > 0.01f && !FlowAudio->IsPlaying()) { FlowAudio->Play(); }
		FlowAudio->SetVolumeMultiplier(V);
		if (V <= 0.01f && FlowAudio->IsPlaying()) { FlowAudio->Stop(); }
	}
	if (Roar)
	{
		const float Dist = FMath::Abs(Ahead);
		Roar->SetVolumeMultiplier(WaveFade * FMath::Clamp(1.1f - Dist / 300000.f, 0.f, 1.f));
		if (!Roar->IsPlaying() && WaveFade > 0.1f && Dist < 250000.f) { Roar->Play(); }
	}
}

void AAyTsunami::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	Age += Dt;
	Grow = FMath::Min(1.f, Grow + Dt / 6.f);
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const bool bPast = Pawn && FVector::DotProduct(Pawn->GetActorLocation() - Front, Dir) < -300000.f;
	if (bPast || Age > 200.f)
	{
		WaveFade = FMath::Max(0.f, WaveFade - Dt / 6.f);
	}
	if (WaveFade > 0.f)
	{
		Front += Dir * Speed * FMath::SmoothStep(0.f, 0.5f, Grow) * Dt;
	}
	if (Age > FloodDuration) { bDraining = true; }
	if (bDraining)
	{
		DrainOffset += 180.f * Dt;
		WaveFade = FMath::Max(0.f, WaveFade - Dt / 3.f);
		if (DrainOffset > FloodRise + 2500.f)
		{
			Destroy();
			return;
		}
	}
	const float Surface = Level - DrainOffset;
	const FQuat Rot = FRotationMatrix::MakeFromX(Dir).ToQuat();
	const float H = Crest * Grow * WaveFade;
	Wave->SetWorldTransform(FTransform(Rot, FVector(Front.X, Front.Y, Surface) - Dir * Depth * 0.5f, FVector(Depth / 100.f, Width / 100.f, FMath::Max(H, 10.f) / 100.f)));
	Wave->SetVisibility(WaveFade > 0.01f);
	Spray->SetWorldTransform(FTransform(Rot, FVector(Front.X, Front.Y, Surface + H * 0.9f) - Dir * Depth * 0.18f, FVector(Depth * 0.22f / 50.f, Width * 0.5f / 50.f, FMath::Max(H, 10.f) * 0.3f / 50.f)));
	Spray->SetVisibility(WaveFade > 0.01f);
	if (SprayMID) { SprayMID->SetScalarParameterValue(TEXT("Fade"), WaveFade * Grow * 0.8f); }
	if (WaveMID) { WaveMID->SetScalarParameterValue(TEXT("Fade"), WaveFade); }
	const float Back = Depth * 0.3f;
	const float Len = FMath::Max(FVector::DotProduct(Origin - Front, -Dir), 1000.f);
	Flood->SetWorldTransform(FTransform(Rot, FVector(Front.X, Front.Y, Surface) - Dir * (Back + Len * 0.5f), FVector(Len / 100.f, Width / 100.f, 1.f)));
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(this))
	{
		D->FloodZ = Surface;
		D->FloodFront = Front - Dir * Depth * 0.2f;
		D->FloodDir = Dir;
		const float Current = FMath::Lerp(250.f, Speed * 0.4f, WaveFade);
		D->FloodCurrent = Dir * Current;
	}
	SweepTimer -= Dt;
	if (SweepTimer <= 0.f)
	{
		SweepTimer = 0.15f;
		Sweep();
	}
	UpdatePlayer(Dt);
}
