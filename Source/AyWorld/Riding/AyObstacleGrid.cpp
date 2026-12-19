#include "Riding/AyObstacleGrid.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/UObjectIterator.h"

UAyObstacleGrid* UAyObstacleGrid::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UAyObstacleGrid>() : nullptr;
}

bool UAyObstacleGrid::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UAyObstacleGrid::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAyObstacleGrid, STATGROUP_Tickables);
}

void UAyObstacleGrid::Tick(float DeltaTime)
{
	ScanTimer -= DeltaTime;
	if (ScanTimer <= 0.f)
	{
		ScanTimer = 2.f;
		Scan();
	}
}

void UAyObstacleGrid::Scan()
{
	const UWorld* World = GetWorld();
	for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
	{
		UInstancedStaticMeshComponent* C = *It;
		if (!C || C->GetWorld() != World || !C->IsRegistered() || Seen.Contains(C))
		{
			continue;
		}
		const UStaticMesh* M = C->GetStaticMesh();
		if (!M)
		{
			continue;
		}
		const FString N = M->GetName();
		float BaseR;
		if (N.Contains(TEXT("TreeMass")))
		{
			continue;
		}
		if (N.Contains(TEXT("Tree")))
		{
			BaseR = 32.f;
		}
		else if (N.Contains(TEXT("Snag")) || N.Contains(TEXT("RootPlate")))
		{
			BaseR = 40.f;
		}
		else
		{
			continue;
		}
		Seen.Add(C);
		const int32 NumInst = C->GetInstanceCount();
		for (int32 i = 0; i < NumInst; ++i)
		{
			FTransform T;
			if (C->GetInstanceTransform(i, T, true))
			{
				const FVector L = T.GetLocation();
				const FTrunk Tr{ FVector2D(L.X, L.Y), BaseR * FMath::Clamp(T.GetScale3D().X, 0.5f, 2.5f) };
				Grid.FindOrAdd(Cell(Tr.P)).Add(Tr);
				++Count;
			}
		}
	}
}

bool UAyObstacleGrid::SweepBlocked(const FVector& From, const FVector& To, float Radius, FVector* OutNormal) const
{
	const FVector2D A(From.X, From.Y), B(To.X, To.Y);
	const FVector2D AB = B - A;
	const float L2 = FMath::Max(AB.SizeSquared(), 1.f);
	const FIntPoint C0 = Cell(FVector2D(FMath::Min(A.X, B.X) - 300.f, FMath::Min(A.Y, B.Y) - 300.f));
	const FIntPoint C1 = Cell(FVector2D(FMath::Max(A.X, B.X) + 300.f, FMath::Max(A.Y, B.Y) + 300.f));
	float BestT = 2.f;
	FVector2D BestN = FVector2D::ZeroVector;
	for (int32 x = C0.X; x <= C1.X; ++x)
	{
		for (int32 y = C0.Y; y <= C1.Y; ++y)
		{
			const TArray<FTrunk>* List = Grid.Find(FIntPoint(x, y));
			if (!List)
			{
				continue;
			}
			for (const FTrunk& Tr : *List)
			{
				const float T = FMath::Clamp(FVector2D::DotProduct(Tr.P - A, AB) / L2, 0.f, 1.f);
				const FVector2D Closest = A + AB * T;
				const float R = Tr.R + Radius;
				if (FVector2D::DistSquared(Tr.P, A) < FMath::Square(R * 0.7f))
				{
					continue;
				}
				if (FVector2D::DistSquared(Closest, Tr.P) < R * R && T < BestT)
				{
					BestT = T;
					BestN = (Closest - Tr.P).GetSafeNormal();
				}
			}
		}
	}
	if (BestT <= 1.f)
	{
		if (OutNormal)
		{
			*OutNormal = BestN.IsNearlyZero() ? -FVector(AB.X, AB.Y, 0.f).GetSafeNormal() : FVector(BestN.X, BestN.Y, 0.f);
		}
		return true;
	}
	return false;
}

void UAyObstacleGrid::RemoveNear(const FVector& Location, float MaxDistance)
{
	const FVector2D P(Location.X, Location.Y);
	const FIntPoint C = Cell(P);
	float Best = MaxDistance * MaxDistance;
	TArray<FTrunk>* BestList = nullptr;
	int32 BestIndex = INDEX_NONE;
	for (int32 x = C.X - 1; x <= C.X + 1; ++x)
	{
		for (int32 y = C.Y - 1; y <= C.Y + 1; ++y)
		{
			if (TArray<FTrunk>* List = Grid.Find(FIntPoint(x, y)))
			{
				for (int32 i = 0; i < List->Num(); ++i)
				{
					const float D = FVector2D::DistSquared((*List)[i].P, P);
					if (D < Best)
					{
						Best = D;
						BestList = List;
						BestIndex = i;
					}
				}
			}
		}
	}
	if (BestList)
	{
		BestList->RemoveAtSwap(BestIndex);
		--Count;
	}
}
