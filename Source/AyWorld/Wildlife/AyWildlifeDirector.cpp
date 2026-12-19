#include "Wildlife/AyWildlifeDirector.h"
#include "Wildlife/AyCreature.h"
#include "Wildlife/AyCreatureSpecies.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "LandscapeProxy.h"
#include "Landscape.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

DEFINE_LOG_CATEGORY_STATIC(LogAyWildlife, Log, All);

AAyWildlifeDirector::AAyWildlifeDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
#if WITH_EDITORONLY_DATA
	bIsSpatiallyLoaded = false;
#endif
}

AAyWildlifeDirector* AAyWildlifeDirector::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AAyWildlifeDirector> It(const_cast<UWorld*>(World)); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

bool AAyWildlifeDirector::LandscapeHeight(const UWorld* World, const FVector& At, float& OutZ, FVector* OutNormal)
{
	static TWeakObjectPtr<ALandscapeProxy> Cached;
	ALandscapeProxy* Land = Cached.Get();
	if (!Land || Land->GetWorld() != World)
	{
		Land = nullptr;
		for (TActorIterator<ALandscapeProxy> It(const_cast<UWorld*>(World)); It; ++It)
		{
			Land = *It;
			if (Cast<ALandscape>(Land))
			{
				break;
			}
		}
		Cached = Land;
	}
	if (!Land)
	{
		return false;
	}
	const TOptional<float> H = Land->GetHeightAtLocation(At);
	if (!H.IsSet())
	{
		return false;
	}
	OutZ = H.GetValue();
	if (OutNormal)
	{
		const float D = 60.f;
		const TOptional<float> HX = Land->GetHeightAtLocation(At + FVector(D, 0.f, 0.f));
		const TOptional<float> HY = Land->GetHeightAtLocation(At + FVector(0.f, D, 0.f));
		const float DX = HX.IsSet() ? HX.GetValue() - OutZ : 0.f;
		const float DY = HY.IsSet() ? HY.GetValue() - OutZ : 0.f;
		*OutNormal = FVector(-DX, -DY, D).GetSafeNormal();
	}
	return true;
}

bool AAyWildlifeDirector::GroundHeight(const UWorld* World, const FVector& At, float& OutZ, FVector* OutNormal, const AActor* Ignore)
{
	if (!LandscapeHeight(World, At, OutZ, OutNormal))
	{
		return false;
	}
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AyRockGround), false, Ignore);
	const FVector Start(At.X, At.Y, OutZ + 1000.f);
	const FVector End(At.X, At.Y, OutZ - 5.f);
	FHitResult Hit;
	for (int32 Try = 0; Try < 16; ++Try)
	{
		if (!World->LineTraceSingleByObjectType(Hit, Start, End, Objects, Query))
		{
			break;
		}
		const UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(Hit.GetComponent());
		const FString Mesh = (SMC && SMC->GetStaticMesh()) ? SMC->GetStaticMesh()->GetName() : FString();
		if (Mesh.StartsWith(TEXT("SM_Rock")) || Mesh.StartsWith(TEXT("SM_Cliff")) || Mesh.StartsWith(TEXT("SM_Outcrop")))
		{
			if (Hit.ImpactPoint.Z > OutZ)
			{
				OutZ = Hit.ImpactPoint.Z;
				if (OutNormal)
				{
					*OutNormal = Hit.ImpactNormal;
				}
			}
			break;
		}
		if (Cast<ALandscapeProxy>(Hit.GetActor()))
		{
			break;
		}
		Query.AddIgnoredComponent(Hit.GetComponent());
	}
	return true;
}

void AAyWildlifeDirector::BeginPlay()
{
	Super::BeginPlay();
	GroupSpawned.Init(false, Groups.Num());
	UE_LOG(LogAyWildlife, Log, TEXT("Faune : %d groupes, %d rivières, %d lacs"), Groups.Num(), Rivers.Num(), Lakes.Num());
}

void AAyWildlifeDirector::EndPlay(const EEndPlayReason::Type Reason)
{
	Creatures.Reset();
	Super::EndPlay(Reason);
}

FAyWaterInfo AAyWildlifeDirector::QueryWater(const FVector& Location, float Margin) const
{
	FAyWaterInfo Out;
	const FVector2D P(Location.X, Location.Y);
	float BestEdge = -1e9f;
	for (const FAyWaterLine& Line : Rivers)
	{
		const int32 N = FMath::Min(Line.Points.Num(), Line.HalfWidths.Num());
		for (int32 i = 0; i + 1 < N; ++i)
		{
			const FVector2D A(Line.Points[i].X, Line.Points[i].Y);
			const FVector2D B(Line.Points[i + 1].X, Line.Points[i + 1].Y);
			const FVector2D AB = B - A;
			const float Len2 = AB.SizeSquared();
			if (Len2 < 1.f)
			{
				continue;
			}
			const float T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / Len2, 0.f, 1.f);
			const float D = FVector2D::Distance(P, A + AB * T);
			const float HalfW = FMath::Lerp(Line.HalfWidths[i], Line.HalfWidths[i + 1], T) + Margin;
			const float Edge = HalfW - D;
			if (Edge > BestEdge)
			{
				BestEdge = Edge;
				Out.SurfaceZ = FMath::Lerp(Line.Points[i].Z, Line.Points[i + 1].Z, T);
				FVector Dn = Line.Points[i + 1] - Line.Points[i];
				Dn.Z = 0.f;
				Out.Downstream = Dn.GetSafeNormal();
				if (Line.Points[i + 1].Z > Line.Points[i].Z)
				{
					Out.Downstream = -Out.Downstream;
				}
			}
		}
	}
	if (BestEdge > 0.f)
	{
		Out.bInWater = true;
		Out.EdgeDistance = BestEdge;
		return Out;
	}
	for (const FAyWaterArea& Lake : Lakes)
	{
		const int32 N = Lake.Outline.Num();
		if (N < 3)
		{
			continue;
		}
		bool bInside = false;
		float MinD = 1e9f;
		for (int32 i = 0, j = N - 1; i < N; j = i++)
		{
			const FVector2D& A = Lake.Outline[i];
			const FVector2D& B = Lake.Outline[j];
			if (((A.Y > P.Y) != (B.Y > P.Y)) && (P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X))
			{
				bInside = !bInside;
			}
			const FVector2D AB = B - A;
			const float T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / FMath::Max(AB.SizeSquared(), 1.f), 0.f, 1.f);
			MinD = FMath::Min(MinD, FVector2D::Distance(P, A + AB * T));
		}
		const float Edge = (bInside ? MinD : -MinD) + Margin;
		if (Edge > 0.f)
		{
			Out.bInWater = true;
			Out.bLake = true;
			Out.SurfaceZ = Lake.SurfaceZ;
			Out.Downstream = FVector::ZeroVector;
			Out.EdgeDistance = Edge;
			return Out;
		}
	}
	return Out;
}

void AAyWildlifeDirector::AlertGroup(AAyCreature* Source, bool bProvoked)
{
	if (!Source || !Source->GetSpecies())
	{
		return;
	}
	const float Radius = FMath::Max(Source->GetSpecies()->HerdRadius * 2.5f, 3000.f);
	const AActor* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Threat = Player ? Player->GetActorLocation() : Source->GetActorLocation();
	for (const TWeakObjectPtr<AAyCreature>& W : Creatures)
	{
		AAyCreature* C = W.Get();
		if (!C || C == Source || C->IsDead())
		{
			continue;
		}
		const bool bSameGroup = C->GetGroupIndex() == Source->GetGroupIndex();
		const float D = FVector::Dist(C->GetActorLocation(), Source->GetActorLocation());
		if ((bSameGroup && D < Radius) || D < 1500.f)
		{
			C->OnGroupAlert(Threat, bProvoked && bSameGroup);
		}
	}
}

void AAyWildlifeDirector::NotifyCreatureRemoved(AAyCreature* Creature)
{
	if (!Creature)
	{
		return;
	}
	Creatures.RemoveAll([Creature](const TWeakObjectPtr<AAyCreature>& W) { return !W.IsValid() || W.Get() == Creature; });
	if (Groups.IsValidIndex(Creature->GetGroupIndex()))
	{
		PendingRespawns.Add(TPair<int32, float>(Creature->GetGroupIndex(), GetWorld()->GetTimeSeconds() + RespawnDelay));
	}
}

bool AAyWildlifeDirector::FindGround(const FVector& Around, FVector& Out) const
{
	float Z;
	if (GroundHeight(GetWorld(), Around, Z))
	{
		Out = FVector(Around.X, Around.Y, Z);
		return true;
	}
	return false;
}

AAyCreature* AAyWildlifeDirector::SpawnOne(int32 GroupIndex, const FVector& Home)
{
	const FAyWildlifeGroup& G = Groups[GroupIndex];
	FRandomStream R(G.Seed * 7919 + Creatures.Num() * 31 + FMath::Rand());
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	const FRotator Rot(0.f, R.FRandRange(-180.f, 180.f), 0.f);
	AAyCreature* C = GetWorld()->SpawnActor<AAyCreature>(AAyCreature::StaticClass(), FTransform(Rot, Home), Params);
	if (!C)
	{
		return nullptr;
	}
	const float Scale = R.FRandRange(G.Species->ScaleRange.X, G.Species->ScaleRange.Y);
	C->Init(G.Species, this, GroupIndex, Home, Scale, R.RandHelper(1 << 30));
	if (G.Leash > 0.f)
	{
		C->SetLeash(G.Leash);
	}
	Creatures.Add(C);
	return C;
}

bool AAyWildlifeDirector::TrySpawnGroup(int32 GroupIndex, const FVector& Viewer)
{
	const FAyWildlifeGroup& G = Groups[GroupIndex];
	if (!G.Species || !G.Species->Mesh || G.Count <= 0)
	{
		return true;
	}
	FRandomStream R(G.Seed + GroupIndex * 101);
	TArray<FVector> Homes;
	for (int32 i = 0; i < G.Count; ++i)
	{
		FVector Base = G.Points.Num() > 0 ? G.Points[i % G.Points.Num()] : G.Center;
		if (G.Points.Num() == 0)
		{
			const float A = R.FRandRange(0.f, 2.f * UE_PI);
			const float D = FMath::Sqrt(R.FRand()) * G.Radius;
			Base += FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, 0.f);
		}
		if (G.Species->Body == EAyCreatureBody::Bird)
		{
			Homes.Add(G.Center + (Base - G.Center) * 0.3f);
			continue;
		}
		if (G.Species->Body == EAyCreatureBody::Fish)
		{
			const FAyWaterInfo W = QueryWater(Base);
			if (!W.bInWater)
			{
				continue;
			}
			Homes.Add(FVector(Base.X, Base.Y, W.SurfaceZ - 40.f));
			continue;
		}
		FVector Ground;
		if (!FindGround(Base, Ground))
		{
			return false;
		}
		if (QueryWater(Ground, 100.f).bInWater)
		{
			continue;
		}
		Homes.Add(Ground);
	}
	for (const FVector& H : Homes)
	{
		SpawnOne(GroupIndex, H);
	}
	UE_LOG(LogAyWildlife, Log, TEXT("Groupe %d (%s) : %d individus"), GroupIndex, *GetNameSafe(G.Species), Homes.Num());
	return true;
}

void AAyWildlifeDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bEnabled)
	{
		return;
	}
	ThinkTimer -= DeltaSeconds;
	if (ThinkTimer > 0.f)
	{
		return;
	}
	ThinkTimer = 0.5f;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	const FVector Viewer = Player->GetActorLocation();
	const float Now = GetWorld()->GetTimeSeconds();
	if (GroupSpawned.Num() != Groups.Num())
	{
		GroupSpawned.Init(false, Groups.Num());
	}

	for (int32 i = 0; i < Groups.Num(); ++i)
	{
		if (!GroupSpawned[i] && Groups[i].Species)
		{
			const bool bBird = Groups[i].Species->Body == EAyCreatureBody::Bird;
			const float Reach = (bBird ? SpawnDistance * 2.f : SpawnDistance) + Groups[i].Radius;
			if (FVector::Dist2D(Viewer, Groups[i].Center) < Reach)
			{
				GroupSpawned[i] = TrySpawnGroup(i, Viewer);
			}
		}
	}

	for (int32 i = PendingRespawns.Num() - 1; i >= 0; --i)
	{
		const int32 G = PendingRespawns[i].Key;
		if (Now > PendingRespawns[i].Value && FVector::Dist2D(Viewer, Groups[G].Center) > 15000.f)
		{
			FVector Ground;
			const FVector Base = Groups[G].Points.Num() > 0 ? Groups[G].Points[FMath::RandHelper(Groups[G].Points.Num())] : Groups[G].Center;
			if (Groups[G].Species && Groups[G].Species->Body != EAyCreatureBody::Quadruped)
			{
				SpawnOne(G, Base);
				PendingRespawns.RemoveAt(i);
			}
			else if (FindGround(Base, Ground) && !QueryWater(Ground, 100.f).bInWater)
			{
				SpawnOne(G, Ground);
				PendingRespawns.RemoveAt(i);
			}
		}
	}

	Creatures.RemoveAll([](const TWeakObjectPtr<AAyCreature>& W) { return !W.IsValid(); });
	for (const TWeakObjectPtr<AAyCreature>& W : Creatures)
	{
		AAyCreature* C = W.Get();
		const bool bBird = C->GetSpecies() && C->GetSpecies()->Body == EAyCreatureBody::Bird;
		const float D = FVector::Dist(Viewer, C->GetActorLocation());
		C->SetDormant(D > (bBird ? DormantDistance * 2.5f : DormantDistance));
		C->ApplyViewLod(D);
	}
}

void AAyWildlifeDirector::SetEnabled(bool bEnable)
{
	bEnabled = bEnable;
	if (!bEnable)
	{
		for (const TWeakObjectPtr<AAyCreature>& W : Creatures)
		{
			if (AAyCreature* C = W.Get())
			{
				C->Destroy();
			}
		}
		Creatures.Reset();
		PendingRespawns.Reset();
	}
	GroupSpawned.Init(false, Groups.Num());
}

void AAyWildlifeDirector::DumpState() const
{
	int32 Alive = 0, Dormant = 0, Dead = 0;
	for (const TWeakObjectPtr<AAyCreature>& W : Creatures)
	{
		if (const AAyCreature* C = W.Get())
		{
			Dead += C->IsDead() ? 1 : 0;
			Dormant += C->IsDormant() ? 1 : 0;
			Alive += C->IsDead() ? 0 : 1;
			UE_LOG(LogAyWildlife, Log, TEXT("%s  %s  état %d  %s"), *GetNameSafe(C->GetSpecies()), *C->GetActorLocation().ToCompactString(),
				(int32)C->GetState(), C->IsDormant() ? TEXT("endormi") : TEXT(""));
		}
	}
	UE_LOG(LogAyWildlife, Log, TEXT("Faune : %d vivants (%d endormis), %d morts"), Alive, Dormant, Dead);
}
