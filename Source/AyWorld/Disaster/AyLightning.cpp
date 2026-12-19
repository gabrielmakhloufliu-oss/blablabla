#include "Disaster/AyLightning.h"
#include "Disaster/AyDisasterDirector.h"
#include "Disaster/AyDisasterTypes.h"
#include "Disaster/AyWeatherDirector.h"
#include "Chop/AyDebrisBurst.h"
#include "Wildlife/AyCreature.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"

AAyLightning::AAyLightning()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

AAyLightning* AAyLightning::Strike(UWorld* World, const FVector& InGround, bool bInIgnite, float InScale)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	AAyLightning* L = World->SpawnActor<AAyLightning>(AAyLightning::StaticClass(), FTransform(InGround), P);
	if (!L)
	{
		return nullptr;
	}
	L->Ground = InGround;
	L->bIgnite = bInIgnite;
	L->Scale = InScale;
	L->Build();
	return L;
}

void AAyLightning::Subdivide(TArray<FVector>& Points, int32 Levels, float Rough)
{
	for (int32 L = 0; L < Levels; ++L)
	{
		TArray<FVector> Next;
		Next.Reserve(Points.Num() * 2);
		for (int32 i = 0; i < Points.Num() - 1; ++i)
		{
			const FVector A = Points[i], B = Points[i + 1];
			const FVector Seg = B - A;
			const FVector Side = FVector::CrossProduct(Seg.GetSafeNormal(), FMath::VRand()).GetSafeNormal();
			Next.Add(A);
			Next.Add((A + B) * 0.5f + Side * Seg.Size() * Rough * FMath::FRandRange(-1.f, 1.f));
		}
		Next.Add(Points.Last());
		Points = MoveTemp(Next);
	}
}

void AAyLightning::AddChannel(const TArray<FVector>& Points, float Radius)
{
	UStaticMesh* Cyl = AyFX::Shape(TEXT("Cylinder"));
	UMaterialInterface* Mat = AyFX::Material(TEXT("M_Bolt"));
	for (int32 i = 0; i < Points.Num() - 1; ++i)
	{
		const FVector A = Points[i], B = Points[i + 1];
		const FVector Seg = B - A;
		const float Len = Seg.Size();
		if (Len < 1.f) { continue; }
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(Cyl);
		C->SetMaterial(0, Mat);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetupAttachment(RootComponent);
		C->SetAbsolute(true, true, true);
		C->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Seg / Len).ToQuat(), (A + B) * 0.5f, FVector(Radius / 50.f, Radius / 50.f, Len * 1.04f / 100.f)));
		C->RegisterComponent();
		Segments.Add(C);
	}
}

void AAyLightning::Build()
{
	const FVector Top = Ground + FVector(FMath::FRandRange(-25000.f, 25000.f), FMath::FRandRange(-25000.f, 25000.f), 150000.f);
	TArray<FVector> Main = { Top, Ground };
	Subdivide(Main, 7, 0.22f);
	AddChannel(Main, 70.f * Scale);
	for (int32 b = 0; b < 5; ++b)
	{
		const int32 From = FMath::RandRange(Main.Num() / 8, Main.Num() * 3 / 4);
		const FVector Start = Main[From];
		const FVector Down = (Main.Last() - Start);
		const FVector End = Start + (Down * FMath::FRandRange(0.15f, 0.4f)) + FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f) * Down.Size() * 0.3f;
		TArray<FVector> Branch = { Start, End };
		Subdivide(Branch, 5, 0.25f);
		AddChannel(Branch, 26.f * Scale);
	}
	auto MakeLight = [this](const FVector& At, float Intensity, float Radius)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetMobility(EComponentMobility::Movable);
		L->SetupAttachment(RootComponent);
		L->SetAbsolute(true, true, true);
		L->SetWorldLocation(At);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(Intensity);
		L->SetAttenuationRadius(Radius);
		L->SetLightColor(FLinearColor(0.75f, 0.82f, 1.f));
		L->SetCastShadows(true);
		L->RegisterComponent();
		return L;
	};
	GroundLight = MakeLight(Ground + FVector(0.f, 0.f, 1500.f), 6.0e8f * Scale, 120000.f);
	SkyLight = MakeLight(Main[Main.Num() / 3], 2.0e9f * Scale, 300000.f);
	SkyLight->SetCastShadows(false);

	if (AAyWeatherDirector* W = AAyWeatherDirector::Get(this)) { W->Flash(0.9f * FMath::Min(Scale, 1.f)); }
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const float Dist = Pawn ? FVector::Dist(Pawn->GetActorLocation(), Ground) : 1e6f;
	AyFX::PlayDistant(this, AyFX::Sound(Dist < 150000.f ? TEXT("S_Thunder_Near") : TEXT("S_Thunder_Far")), Ground, 1.f, 60000.f, 1500000.f, true);
	if (!bIgnite)
	{
		return;
	}
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(this))
	{
		D->Ignite(Ground, 2600.f, 30, true);
		D->AddScorch(Ground, 1800.f, 1.f);
		D->ClearPlants(Ground, 700.f);
		D->ShakePlayer(Ground, 0.6f, 60000.f);
		for (TActorIterator<AAyCreature> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead() && FVector::DistSquared(It->GetActorLocation(), Ground) < 1500.f * 1500.f)
			{
				It->ReceiveHit(5000.f, Ground, nullptr);
			}
		}
	}
	static FAyDebrisParams Sparks;
	if (!Sparks.Mesh)
	{
		Sparks.Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/VFX/Chop/SM_FX_Cube.SM_FX_Cube"));
		Sparks.Material = AyFX::Material(TEXT("M_Spark"));
		Sparks.Count = 60;
		Sparks.Speed = FVector2D(800.f, 2600.f);
		Sparks.ConeAngle = 75.f;
		Sparks.ShapeScale = FVector(0.08f, 0.02f, 0.02f);
		Sparks.Life = FVector2D(0.5f, 1.4f);
		Sparks.Drag = 0.8f;
	}
	if (Sparks.Mesh && Sparks.Material)
	{
		AAyDebrisBurst::Spawn(GetWorld(), Sparks, Ground + FVector(0.f, 0.f, 50.f), FVector::UpVector, FVector(60.f));
	}
}

void AAyLightning::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const bool bOn = Age < 0.09f || (Age > 0.16f && Age < 0.3f) || (Age > 0.42f && Age < 0.55f);
	for (UStaticMeshComponent* S : Segments)
	{
		if (S) { S->SetVisibility(bOn); }
	}
	if (GroundLight) { GroundLight->SetVisibility(bOn); }
	if (SkyLight) { SkyLight->SetVisibility(bOn); }
	if (bOn && Age > 0.15f)
	{
		if (AAyWeatherDirector* W = AAyWeatherDirector::Get(this)) { W->Flash(0.5f * FMath::Min(Scale, 1.f)); }
	}
	if (Age > 0.8f)
	{
		Destroy();
	}
}
