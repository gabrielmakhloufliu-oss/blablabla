#include "Disaster/AyTornado.h"
#include "Disaster/AyDisasterDirector.h"
#include "Disaster/AyDisasterTypes.h"
#include "Wildlife/AyCreature.h"
#include "AyWorldCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"
#include "EngineUtils.h"

AAyTornado::AAyTornado()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

AAyTornado* AAyTornado::Spawn(UWorld* World, const FVector& At)
{
	AAyDisasterDirector* Dir = AAyDisasterDirector::Get(World);
	float Z = At.Z;
	if (Dir) { Dir->GroundZ(FVector2D(At), Z); }
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	return World->SpawnActor<AAyTornado>(AAyTornado::StaticClass(), FTransform(FVector(At.X, At.Y, Z)), P);
}

void AAyTornado::BeginPlay()
{
	Super::BeginPlay();
	auto MakeMesh = [this](UStaticMesh* Mesh, UMaterialInterface* Mat, TObjectPtr<UMaterialInstanceDynamic>* OutMID)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(Mesh);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(true);
		C->bCastVolumetricTranslucentShadow = true;
		C->SetupAttachment(RootComponent);
		C->SetBoundsScale(2.f);
		C->RegisterComponent();
		if (Mat)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, this);
			C->SetMaterial(0, MID);
			if (OutMID) { *OutMID = MID; }
		}
		return C;
	};
	UStaticMesh* Funnel = AyFX::Mesh(TEXT("SM_Tornado_Funnel"));
	UMaterialInterface* FunnelMat = AyFX::Material(TEXT("M_Tornado"));
	const float Scales[3] = { 1.f, 0.78f, 0.52f };
	for (int32 i = 0; i < 3; ++i)
	{
		TObjectPtr<UMaterialInstanceDynamic> MID;
		Shells.Add(MakeMesh(Funnel, FunnelMat, &MID));
		if (MID)
		{
			MID->SetScalarParameterValue(TEXT("Layer"), (float)i);
			MID->SetScalarParameterValue(TEXT("Opacity"), i == 0 ? 0.55f : i == 1 ? 0.7f : 0.85f);
			MID->SetScalarParameterValue(TEXT("SwirlSpeed"), 0.35f + i * 0.25f);
		}
		ShellMIDs.Add(MID);
		Shells[i]->SetRelativeScale3D(FVector(TopRadius / 100.f * Scales[i], TopRadius / 100.f * Scales[i], Height / 100.f * (1.f - i * 0.04f)));
	}
	Dust = MakeMesh(AyFX::Shape(TEXT("Sphere")), AyFX::Material(TEXT("M_DustCloud")), &DustMID);
	DustOuter = MakeMesh(AyFX::Shape(TEXT("Sphere")), nullptr, nullptr);
	DustOuter->SetMaterial(0, DustMID);
	Dust->SetCastShadow(false);
	DustOuter->SetCastShadow(false);

	Debris = NewObject<UInstancedStaticMeshComponent>(this);
	Debris->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/VFX/Chop/SM_FX_Cube.SM_FX_Cube")));
	Debris->SetMaterial(0, AyFX::Material(TEXT("M_TornadoDebris")));
	Debris->SetMobility(EComponentMobility::Movable);
	Debris->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Debris->SetCastShadow(false);
	Debris->SetupAttachment(RootComponent);
	Debris->SetAbsolute(true, true, true);
	Debris->RegisterComponent();
	TArray<FTransform> Init;
	for (int32 i = 0; i < 260; ++i)
	{
		FBit B;
		B.Angle = FMath::FRandRange(0.f, 2.f * PI);
		B.H = FMath::FRandRange(0.f, 30000.f);
		B.Radius = FMath::FRandRange(0.5f, 1.25f);
		B.Climb = FMath::FRandRange(600.f, 2400.f);
		B.Spin = FMath::FRandRange(-6.f, 6.f);
		B.Size = FMath::FRandRange(0.08f, 0.45f) * (FMath::FRand() < 0.08f ? 3.f : 1.f);
		B.Shape = FMath::RandBool() ? FVector(1.f, FMath::FRandRange(0.4f, 0.9f), FMath::FRandRange(0.3f, 0.7f)) : FVector(FMath::FRandRange(2.f, 5.f), 0.25f, 0.25f);
		Bits.Add(B);
		Init.Add(FTransform(GetActorLocation()));
	}
	Debris->AddInstances(Init, false, true);

	Roar = NewObject<UAudioComponent>(this);
	Roar->SetSound(AyFX::Sound(TEXT("S_Tornado_Loop")));
	Roar->bAllowSpatialization = false;
	Roar->bAutoActivate = false;
	Roar->SetupAttachment(RootComponent);
	Roar->RegisterComponent();
	Roar->Play();
	Roar->SetVolumeMultiplier(0.f);

	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Heading = (Pawn->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (Heading.IsNearlyZero()) { Heading = FVector(1.f, 0.f, 0.f); }
		WantHeading = Heading;
	}
}

void AAyTornado::EndPlay(const EEndPlayReason::Type Reason)
{
	if (AAyDisasterDirector* Dir = AAyDisasterDirector::Get(this))
	{
		Dir->ReleaseTornado(this);
	}
	if (bPlayerCaught)
	{
		if (ACharacter* C = UGameplayStatics::GetPlayerCharacter(this, 0)) { C->GetCharacterMovement()->SetMovementMode(MOVE_Falling); }
	}
	Super::EndPlay(Reason);
}

FVector AAyTornado::GetAxisAt(float H) const
{
	const float T = FMath::Clamp(H / Height, 0.f, 1.5f);
	return GetActorLocation() + Lean * T * T + FVector(0.f, 0.f, H);
}

float AAyTornado::GetRadiusAt(float H) const
{
	const float T = FMath::Clamp(H / Height, 0.f, 1.f);
	return TopRadius * (0.08f + 0.92f * FMath::Pow(T, 1.8f)) * FMath::Max(Grow, 0.15f);
}

void AAyTornado::Steer(float Dt)
{
	AAyDisasterDirector* Dir = AAyDisasterDirector::Get(this);
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Dir || !Pawn)
	{
		return;
	}
	const FVector Here = GetActorLocation();
	const FVector ToPlayer = Pawn->GetActorLocation() - Here;
	const float Dist = ToPlayer.Size2D();
	ClosestToPlayer = FMath::Min(ClosestToPlayer, Dist);
	if (Dist < 3500.f) { bPassedPlayer = true; }
	if (bPassedPlayer)
	{
		if (Dist > ClosestToPlayer + 25000.f) { Dissipate(); }
		return;
	}
	SteerTimer -= Dt;
	if (SteerTimer > 0.f)
	{
		return;
	}
	SteerTimer = 0.4f;
	const FVector Base = ToPlayer.GetSafeNormal2D();
	float Best = UE_BIG_NUMBER;
	float HereZ = Here.Z;
	Dir->GroundZ(FVector2D(Here), HereZ);
	for (int32 k = -4; k <= 4; ++k)
	{
		const float A = k * 17.5f;
		const FVector D = Base.RotateAngleAxis(A, FVector::UpVector);
		float Sum = 0.f;
		int32 N = 0;
		for (const float Ahead : { 4000.f, 9000.f, 15000.f })
		{
			float Z;
			if (Dir->GroundZ(FVector2D(Here + D * Ahead), Z)) { Sum += Z; ++N; }
		}
		if (N == 0) { continue; }
		const float Cost = (Sum / N - HereZ) + FMath::Square(A / 70.f) * 2500.f + FMath::Abs(A) * 8.f;
		if (Cost < Best)
		{
			Best = Cost;
			WantHeading = D;
		}
	}
}

void AAyTornado::Capture()
{
	AAyDisasterDirector* Dir = AAyDisasterDirector::Get(this);
	if (!Dir || Grow < 0.3f || bDissipating)
	{
		return;
	}
	const FVector Base = GetActorLocation();
	const float R = CaptureRadius * Grow;
	TArray<int32> Ids;
	Dir->QueryTrees(Base, R, Ids);
	int32 Taken = Dir->CountTornadoFlyers(this);
	for (const int32 Id : Ids)
	{
		const FVector Foot = Dir->GetTree(Id).Xf.GetLocation();
		const float H = Dir->GetTree(Id).Height;
		const bool bFly = Taken < 170;
		FAyFlyer* F = Dir->TakeTree(Id, bFly ? EAyFlyerMode::Orbit : EAyFlyerMode::Rest);
		if (!F)
		{
			continue;
		}
		++Taken;
		const FVector Rel = Foot - Base;
		F->Tornado = this;
		F->OrbitRadius = Rel.Size2D();
		F->OrbitAngle = FMath::Atan2(Rel.Y, Rel.X);
		F->OrbitHeight = Foot.Z - Base.Z + H * 0.45f;
		F->OrbitClimb = FMath::FRandRange(900.f, 2600.f);
		F->ReleaseHeight = FMath::FRandRange(18000.f, 60000.f);
		F->Spin = FMath::VRand() * FMath::FRandRange(0.6f, 2.f);
	}
	for (TActorIterator<AAyCreature> It(GetWorld()); It; ++It)
	{
		AAyCreature* C = *It;
		if (C->IsDead() || FVector::DistSquared2D(C->GetActorLocation(), Base) > FMath::Square(R * 1.3f))
		{
			continue;
		}
		const FVector Rel = C->GetActorLocation() - Base;
		if (FAyFlyer* F = Dir->AddCreatureFlyer(C, EAyFlyerMode::Orbit, FVector::ZeroVector))
		{
			F->Tornado = this;
			F->OrbitRadius = Rel.Size2D();
			F->OrbitAngle = FMath::Atan2(Rel.Y, Rel.X);
			F->OrbitHeight = Rel.Z + 50.f;
			F->OrbitClimb = FMath::FRandRange(1200.f, 2600.f);
			F->ReleaseHeight = FMath::FRandRange(8000.f, 30000.f);
		}
	}
	PlantTimer -= 0.1f;
	if (PlantTimer <= 0.f)
	{
		PlantTimer = 0.3f;
		Dir->ClearPlants(Base, R * 0.8f);
	}
	WaterTarget = 0.f;
	for (TActorIterator<AWaterBody> It(GetWorld()); It; ++It)
	{
		UWaterBodyComponent* W = It->GetWaterBodyComponent();
		if (!W || !W->Bounds.GetBox().ExpandBy(R).IsInsideXY(Base))
		{
			continue;
		}
		const auto Q = W->TryQueryWaterInfoClosestToWorldLocation(Base, EWaterBodyQueryFlags::ComputeLocation | EWaterBodyQueryFlags::ComputeImmersionDepth);
		if (Q.HasValue() && FVector::Dist2D(Q.GetValue().GetWaterPlaneLocation(), Base) < R * 0.6f && Q.GetValue().GetWaterSurfaceLocation().Z > Base.Z - 300.f)
		{
			WaterTarget = 1.f;
			break;
		}
	}
}

void AAyTornado::UpdatePlayer(float Dt)
{
	AAyWorldCharacter* Char = Cast<AAyWorldCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Char || bPlayerDone)
	{
		return;
	}
	UCharacterMovementComponent* Move = Char->GetCharacterMovement();
	const FVector Base = GetActorLocation();
	if (!bPlayerCaught)
	{
		const FVector Rel = Char->GetActorLocation() - Base;
		if (Grow > 0.6f && !bDissipating && Rel.Size2D() < CaptureRadius * 0.85f && !Char->IsMounted())
		{
			bPlayerCaught = true;
			PlayerAngle = FMath::Atan2(Rel.Y, Rel.X);
			PlayerR = Rel.Size2D();
			PlayerH = FMath::Max(Rel.Z, 100.f);
			PlayerRelease = FMath::FRandRange(7000.f, 11000.f);
			Move->SetMovementMode(MOVE_Flying);
			Char->SuppressFallDamage(30.f);
		}
		return;
	}
	PlayerH += 1400.f * Dt;
	PlayerR = FMath::FInterpTo(PlayerR, FMath::Max(GetRadiusAt(PlayerH) * 0.7f, 1500.f), Dt, 0.6f);
	PlayerAngle += SwirlSpeed * 0.55f / FMath::Max(PlayerR, 1000.f) * Dt;
	const FVector Want = GetAxisAt(PlayerH) + FVector(FMath::Cos(PlayerAngle), FMath::Sin(PlayerAngle), 0.f) * PlayerR;
	const FVector V = (Want - Char->GetActorLocation()) / FMath::Max(Dt, 0.001f);
	Move->Velocity = V.GetClampedToMaxSize(9000.f);
	Char->AddCameraKick(FMath::FRandRange(-0.4f, 0.4f), FMath::FRandRange(-0.8f, 0.8f), 0.f);
	if (PlayerH > PlayerRelease || bDissipating)
	{
		bPlayerCaught = false;
		bPlayerDone = true;
		Move->SetMovementMode(MOVE_Falling);
		const FVector Out = (Char->GetActorLocation() - GetAxisAt(PlayerH)).GetSafeNormal2D();
		Char->LaunchCharacter(Out * 2600.f + FVector(0.f, 0.f, 600.f) + Move->Velocity.GetSafeNormal2D() * 1500.f, true, true);
		Char->SuppressFallDamage(30.f);
	}
}

void AAyTornado::UpdateVisuals(float Dt)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float G = Grow * Fade;
	const float Scales[3] = { 1.f, 0.78f, 0.52f };
	const float Speeds[3] = { 55.f, 85.f, 130.f };
	for (int32 i = 0; i < Shells.Num(); ++i)
	{
		Shells[i]->SetRelativeRotation(FRotator(0.f, -Now * Speeds[i], 0.f));
		Shells[i]->SetRelativeScale3D(FVector(TopRadius / 100.f * Scales[i] * FMath::Max(G, 0.05f), TopRadius / 100.f * Scales[i] * FMath::Max(G, 0.05f),
			Height / 100.f * (1.f - i * 0.04f) * FMath::Max(FMath::Sqrt(G), 0.05f)));
		if (UMaterialInstanceDynamic* M = ShellMIDs[i])
		{
			M->SetVectorParameterValue(TEXT("Lean"), FLinearColor(Lean.X, Lean.Y, 0.f, 0.f));
			M->SetScalarParameterValue(TEXT("Fade"), FMath::Clamp(G * 1.4f, 0.f, 1.f));
			M->SetScalarParameterValue(TEXT("Water"), Water);
		}
	}
	const float DustR = 5500.f * FMath::Max(G, 0.1f);
	Dust->SetRelativeScale3D(FVector(DustR / 50.f, DustR / 50.f, DustR * 0.45f / 50.f));
	Dust->SetRelativeLocation(FVector(0.f, 0.f, DustR * 0.1f));
	Dust->SetRelativeRotation(FRotator(0.f, -Now * 70.f, 0.f));
	DustOuter->SetRelativeScale3D(FVector(DustR * 1.7f / 50.f, DustR * 1.7f / 50.f, DustR * 0.28f / 50.f));
	DustOuter->SetRelativeRotation(FRotator(0.f, -Now * 40.f, 0.f));
	if (DustMID)
	{
		DustMID->SetScalarParameterValue(TEXT("Fade"), FMath::Clamp(G * 1.5f, 0.f, 1.f));
		DustMID->SetScalarParameterValue(TEXT("Water"), Water);
		DustMID->SetScalarParameterValue(TEXT("Displace"), DustR * 0.3f);
	}
	TArray<FTransform> Xfs;
	Xfs.SetNum(Bits.Num());
	for (int32 i = 0; i < Bits.Num(); ++i)
	{
		FBit& B = Bits[i];
		B.H += B.Climb * Dt;
		if (B.H > 35000.f) { B.H = FMath::FRandRange(0.f, 2000.f); }
		const float R = GetRadiusAt(B.H) * B.Radius + 600.f;
		B.Angle += SwirlSpeed / R * Dt;
		const FVector P = GetAxisAt(B.H) + FVector(FMath::Cos(B.Angle), FMath::Sin(B.Angle), 0.f) * R;
		Xfs[i] = FTransform(FRotator(Now * B.Spin * 40.f, Now * B.Spin * 25.f, B.Spin * 10.f), P, B.Shape * (B.Size * G));
	}
	Debris->BatchUpdateInstancesTransforms(0, Xfs, true, true, true);
	if (Roar)
	{
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			const float D = PC->PlayerCameraManager ? FVector::Dist2D(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation()) : 0.f;
			Roar->SetVolumeMultiplier(G * FMath::Clamp(1.2f - D / 250000.f, 0.f, 1.f));
		}
	}
}

void AAyTornado::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	Age += Dt;
	Grow = FMath::Min(1.f, Grow + Dt / 7.f);
	if (Age > 240.f) { Dissipate(); }
	if (bDissipating)
	{
		Fade = FMath::Max(0.f, Fade - Dt / 8.f);
		if (Fade <= 0.f)
		{
			Destroy();
			return;
		}
	}
	Steer(Dt);
	const float MaxTurn = FMath::DegreesToRadians(22.f) * Dt;
	const float Ang = FMath::Acos(FMath::Clamp(FVector::DotProduct(Heading, WantHeading), -1.f, 1.f));
	if (Ang > KINDA_SMALL_NUMBER)
	{
		const float Sign = FVector::CrossProduct(Heading, WantHeading).Z >= 0.f ? 1.f : -1.f;
		Heading = Heading.RotateAngleAxis(FMath::RadiansToDegrees(FMath::Min(Ang, MaxTurn)) * Sign, FVector::UpVector).GetSafeNormal2D();
	}
	const float V = Speed * FMath::SmoothStep(0.2f, 0.9f, Grow) * (bDissipating ? 0.6f : 1.f);
	const FVector Wobble = FVector(FMath::Sin(Age * 0.7f), FMath::Cos(Age * 0.53f), 0.f) * 250.f;
	Velocity = Heading * V + Wobble;
	FVector P = GetActorLocation() + Velocity * Dt;
	if (AAyDisasterDirector* Dir = AAyDisasterDirector::Get(this))
	{
		float Z;
		if (Dir->GroundZ(FVector2D(P), Z)) { P.Z = FMath::FInterpTo(GetActorLocation().Z, Z, Dt, 3.f); }
	}
	SetActorLocation(P);
	const FVector WantLean = -Velocity * 4.f + FVector(FMath::Sin(Age * 0.21f), FMath::Cos(Age * 0.17f), 0.f) * 6000.f;
	Lean = FMath::VInterpTo(Lean, WantLean.GetClampedToMaxSize(26000.f), Dt, 0.4f);
	Water = FMath::FInterpTo(Water, WaterTarget, Dt, 0.7f);

	CaptureTimer -= Dt;
	if (CaptureTimer <= 0.f)
	{
		CaptureTimer = 0.1f;
		Capture();
	}
	UpdatePlayer(Dt);
	UpdateVisuals(Dt);
}
