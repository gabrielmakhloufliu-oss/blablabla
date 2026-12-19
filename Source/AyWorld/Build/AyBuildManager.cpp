#include "Build/AyBuildManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "Build/AyTerrainSubsystem.h"

AAyBuildManager::AAyBuildManager()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

AAyBuildManager* AAyBuildManager::Get(UWorld* World, const TArray<FAyPieceDef>& InDefs)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AAyBuildManager> It(World); It; ++It)
	{
		return *It;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	AAyBuildManager* M = World->SpawnActor<AAyBuildManager>(AAyBuildManager::StaticClass(), FTransform::Identity, Params);
	if (M)
	{
		M->Defs = InDefs;
		M->Components.SetNum(InDefs.Num());
		M->InstanceOwners.SetNum(InDefs.Num());
	}
	return M;
}

int32 AAyBuildManager::FindDef(FName Item) const
{
	return Defs.IndexOfByPredicate([Item](const FAyPieceDef& D) { return D.Item == Item; });
}

UInstancedStaticMeshComponent* AAyBuildManager::GetComponent(int32 Def)
{
	if (!Defs.IsValidIndex(Def) || !Defs[Def].Mesh)
	{
		return nullptr;
	}
	if (!Components[Def])
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Pieces_%s"), *Defs[Def].Item.ToString()));
		C->SetStaticMesh(Defs[Def].Mesh);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionProfileName(TEXT("BlockAll"));
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		Components[Def] = C;
	}
	return Components[Def];
}

int32 AAyBuildManager::AddPiece(int32 Def, const FTransform& Transform)
{
	if (!Defs.IsValidIndex(Def))
	{
		return INDEX_NONE;
	}
	++ChangeCounter;
	FAyPlacedPiece P;
	P.Def = Def;
	P.Transform = Transform;
	const int32 Id = Pieces.Add(P);
	if (UAyTerrainSubsystem* T = UAyTerrainSubsystem::Get(this))
	{
		const FBox Box = FBox(-Defs[Def].Size * 0.5f, Defs[Def].Size * 0.5f).TransformBy(Transform);
		T->HideFoliageInBox(Box.ExpandBy(FVector(8.f, 8.f, 0.f)));
	}
	if (Defs[Def].Mode == EAyPlaceMode::Door)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AAyBuildDoor* Door = GetWorld()->SpawnActor<AAyBuildDoor>(AAyBuildDoor::StaticClass(), Transform, Params);
		if (Door)
		{
			Door->Init(Defs[Def]);
			Door->PieceId = Id;
			Pieces[Id].Actor = Door;
		}
		return Id;
	}
	if (UInstancedStaticMeshComponent* C = GetComponent(Def))
	{
		Pieces[Id].Instance = C->AddInstance(Transform, true);
		TArray<int32>& Owners = InstanceOwners[Def];
		Owners.SetNum(FMath::Max(Owners.Num(), Pieces[Id].Instance + 1));
		Owners[Pieces[Id].Instance] = Id;
	}
	return Id;
}

int32 AAyBuildManager::PieceFromHit(const FHitResult& Hit) const
{
	if (const AAyBuildDoor* Door = Cast<AAyBuildDoor>(Hit.GetActor()))
	{
		return Door->PieceId;
	}
	const UPrimitiveComponent* Comp = Hit.GetComponent();
	const int32 Def = Components.IndexOfByKey(Comp);
	if (Def == INDEX_NONE || Hit.Item == INDEX_NONE || !InstanceOwners[Def].IsValidIndex(Hit.Item))
	{
		return INDEX_NONE;
	}
	return InstanceOwners[Def][Hit.Item];
}

int32 AAyBuildManager::RemovePiece(int32 Id)
{
	if (!Pieces.IsValidIndex(Id) || !Pieces[Id].IsValid())
	{
		return INDEX_NONE;
	}
	++ChangeCounter;
	FAyPlacedPiece& P = Pieces[Id];
	const int32 Def = P.Def;
	if (P.Actor)
	{
		P.Actor->Destroy();
	}
	else if (UInstancedStaticMeshComponent* C = Components.IsValidIndex(Def) ? Components[Def].Get() : nullptr)
	{
		const int32 Removed = P.Instance;
		C->RemoveInstance(Removed);
		TArray<int32>& Owners = InstanceOwners[Def];
		Owners.RemoveAt(Removed);
		for (int32 i = Removed; i < Owners.Num(); ++i)
		{
			if (Pieces.IsValidIndex(Owners[i])) { Pieces[Owners[i]].Instance = i; }
		}
	}
	P = FAyPlacedPiece();
	return Def;
}

bool AAyBuildManager::Overlaps(const FTransform& Transform, const FVector& HalfExtent) const
{
	TArray<FOverlapResult> Hits;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AyBuildOverlap), false);
	GetWorld()->OverlapMultiByChannel(Hits, Transform.GetLocation(), Transform.GetRotation(), ECC_WorldStatic,
		FCollisionShape::MakeBox(HalfExtent), Query);
	for (const FOverlapResult& O : Hits)
	{
		const AActor* A = O.GetActor();
		if (A == this || Cast<AAyBuildDoor>(A))
		{
			return true;
		}
	}
	return false;
}

int32 AAyBuildManager::GetPieceCount() const
{
	int32 N = 0;
	for (const FAyPlacedPiece& P : Pieces) { N += P.IsValid() ? 1 : 0; }
	return N;
}

AAySettlingPiece::AAySettlingPiece()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetMobility(EComponentMobility::Movable);
}

void AAySettlingPiece::Init(int32 InDef, const FAyPieceDef& DefData, const FTransform& InFrom, const FTransform& InTo)
{
	Def = InDef;
	From = InFrom;
	To = InTo;
	LandSound = DefData.PlaceSound;
	Mesh->SetStaticMesh(DefData.Mesh);
	WobbleAxis = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
	SetActorTransform(From);
}

void AAySettlingPiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	constexpr float Flight = 0.42f, Settle = 0.45f;
	if (Age < Flight)
	{
		const float T = Age / Flight;
		FVector P = FMath::Lerp(From.GetLocation(), To.GetLocation(), T);
		P.Z += FMath::Sin(T * PI) * 35.f;
		const FQuat Q = FQuat::Slerp(From.GetRotation(), To.GetRotation() * FQuat(WobbleAxis, 0.6f), T);
		SetActorLocationAndRotation(P, Q);
		return;
	}
	if (!bLanded)
	{
		bLanded = true;
		if (LandSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, LandSound, To.GetLocation(), 0.8f, FMath::FRandRange(0.9f, 1.1f));
		}
	}
	const float S = (Age - Flight) / Settle;
	if (S < 1.f)
	{
		const float Damp = FMath::Exp(-5.f * S);
		const float Ang = 0.6f * Damp * FMath::Cos(S * 3.f * PI);
		const FVector P = To.GetLocation() + FVector(0.f, 0.f, FMath::Abs(FMath::Sin(S * 2.f * PI)) * 6.f * Damp);
		SetActorLocationAndRotation(P, To.GetRotation() * FQuat(WobbleAxis, Ang));
		return;
	}
	if (AAyBuildManager* M = AAyBuildManager::Get(GetWorld(), {}))
	{
		M->AddPiece(Def, To);
	}
	Destroy();
}

AAyBuildDoor::AAyBuildDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(RootComponent);
	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Hinge);
	Leaf->SetCollisionProfileName(TEXT("BlockAll"));
}

void AAyBuildDoor::Init(const FAyPieceDef& Def)
{
	Leaf->SetStaticMesh(Def.Mesh);
	Hinge->SetRelativeLocation(FVector(-Def.Size.X * 0.5f, 0.f, 0.f));
	Leaf->SetRelativeLocation(FVector(Def.Size.X * 0.5f, 0.f, 0.f));
	Sound = Def.PlaceSound;
}

void AAyBuildDoor::Toggle()
{
	bOpen = !bOpen;
	SetActorTickEnabled(true);
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), 0.6f, bOpen ? 1.1f : 0.9f);
	}
}

void AAyBuildDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Target = bOpen ? 100.f : 0.f;
	Angle = FMath::FInterpTo(Angle, Target, DeltaSeconds, 4.f);
	Hinge->SetRelativeRotation(FRotator(0.f, Angle, 0.f));
	if (FMath::IsNearlyEqual(Angle, Target, 0.2f))
	{
		Angle = Target;
		Hinge->SetRelativeRotation(FRotator(0.f, Angle, 0.f));
		SetActorTickEnabled(false);
	}
}
