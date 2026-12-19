#include "Build/AyTerrainChunk.h"
#include "Build/AyTerrainSubsystem.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"

using namespace UE::Geometry;

namespace AyTerrainChunkLocal
{
	UDynamicMeshComponent* MakeMeshComponent(AActor* Owner, const TCHAR* Name)
	{
		UDynamicMeshComponent* C = Owner->CreateDefaultSubobject<UDynamicMeshComponent>(Name);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->bUseAsyncCooking = true;
		return C;
	}
}
using namespace AyTerrainChunkLocal;

AAyTerrainChunk::AAyTerrainChunk()
{
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(false);

	CollisionMesh = MakeMeshComponent(this, TEXT("Collision"));
	RootComponent = CollisionMesh;
	CollisionMesh->SetCollisionProfileName(TEXT("BlockAll"));
	CollisionMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CollisionMesh->SetVisibility(false);
	CollisionMesh->SetHiddenInGame(true);
	CollisionMesh->SetCastShadow(false);
	CollisionMesh->SetEnableRaytracing(false);

	VisualMesh = MakeMeshComponent(this, TEXT("Visual"));
	VisualMesh->SetupAttachment(CollisionMesh);
	VisualMesh->SetCastShadow(true);

	WaterMesh = MakeMeshComponent(this, TEXT("Water"));
	WaterMesh->SetupAttachment(CollisionMesh);
	WaterMesh->SetCastShadow(false);
	WaterMesh->SetVisibility(false);
}

bool AAyTerrainChunk::Initialize(UAyTerrainSubsystem* InOwner, FIntPoint InCoord)
{
	Owner = InOwner;
	Coord = InCoord;
	const int32 N = Cells * Cells;
	H0.SetNumUninitialized(N);
	Cut.SetNumZeroed(N);
	Loose.SetNumZeroed(N);
	Water.SetNumZeroed(N);
	Wet.SetNumZeroed(N);
	Comp.SetNumZeroed(N * (int32)EAyGround::Count);
	Class.SetNumZeroed(N);
	Noise.SetNumUninitialized(N);
	SkirtH0.SetNumUninitialized((Cells + 1) * 2);

	const FVector2D O = Origin();
	const UAyGroundProfile* Profile = InOwner->GetProfile();
	int32 Missing = 0;
	float Last = 0.f;
	auto Sample = [&](float X, float Y) -> float
	{
		float Z;
		if (InOwner->SampleLandscape(FVector2D(X, Y), Z))
		{
			Last = Z;
			return Z;
		}
		++Missing;
		return Last;
	};
	for (int32 Y = 0; Y < Cells; ++Y)
	{
		for (int32 X = 0; X < Cells; ++X)
		{
			const int32 I = Index(X, Y);
			const float WX = O.X + X * Spacing, WY = O.Y + Y * Spacing;
			H0[I] = Sample(WX, WY);
			const int32 GX = Coord.X * Cells + X, GY = Coord.Y * Cells + Y;
			const float N1 = FMath::PerlinNoise2D(FVector2D(GX, GY) * 0.035f);
			const float N2 = FMath::PerlinNoise2D(FVector2D(GX, GY) * 0.11f + FVector2D(37.f, 11.f));
			Noise[I] = (uint8)FMath::Clamp(FMath::RoundToInt((0.5f + N1 * 0.7f + N2 * 0.3f) * 255.f), 0, 255);
			Class[I] = (uint8)(Profile ? Profile->ClassAt(FVector2D(WX, WY)) : EAyGroundClass::Meadow);
		}
	}
	for (int32 K = 0; K <= Cells; ++K)
	{
		SkirtH0[K] = Sample(O.X + Cells * Spacing, O.Y + K * Spacing);
		SkirtH0[Cells + 1 + K] = Sample(O.X + K * Spacing, O.Y + Cells * Spacing);
	}
	if (Missing > Cells * Cells / 4)
	{
		return false;
	}
	for (int32 Y = 1; Y < Cells - 1; ++Y)
	{
		for (int32 X = 1; X < Cells - 1; ++X)
		{
			const float DX = (H0[Index(X + 1, Y)] - H0[Index(X - 1, Y)]) / (2.f * Spacing);
			const float DY = (H0[Index(X, Y + 1)] - H0[Index(X, Y - 1)]) / (2.f * Spacing);
			if (FMath::Sqrt(DX * DX + DY * DY) > 0.8f)
			{
				Class[Index(X, Y)] = (uint8)EAyGroundClass::Rocky;
			}
		}
	}
	SetActorLocation(FVector(O.X, O.Y, 0.f));
	bMeshDirty = true;
	bCollisionDirty = true;
	return true;
}

void AAyTerrainChunk::RebuildMeshes(bool bWithCollision)
{
	UAyTerrainSubsystem* Sub = Owner.Get();
	if (!Sub)
	{
		return;
	}
	constexpr int32 V = Cells + 1;
	constexpr int32 NG = (int32)EAyGround::Count;
	const int32 GX0 = Coord.X * Cells, GY0 = Coord.Y * Cells;

	TArray<float> H, Wt;
	TArray<FVector4f> Col;
	TArray<FVector2f> UV1, UV2;
	TArray<uint8> Active;
	TArray<float> Lift;
	Lift.SetNumUninitialized(V * V);
	H.SetNumUninitialized(V * V);
	Wt.SetNumUninitialized(V * V);
	Col.SetNumUninitialized(V * V);
	UV1.SetNumUninitialized(V * V);
	UV2.SetNumUninitialized(V * V);
	Active.SetNumUninitialized(V * V);
	bool bAnyActive = false;
	bool bAnyWater = false;
	for (int32 Y = 0; Y < V; ++Y)
	{
		for (int32 X = 0; X < V; ++X)
		{
			const int32 K = Y * V + X;
			H[K] = Sub->VertexHeight(GX0 + X, GY0 + Y);
			Lift[K] = Sub->VertexLift(GX0 + X, GY0 + Y);
			float W[NG], WetV, Humus;
			bool bActive;
			Sub->VertexSurface(GX0 + X, GY0 + Y, W, WetV, Humus, bActive);
			Col[K] = FVector4f(W[0], W[1], W[2], W[3]);
			UV1[K] = FVector2f(W[4], W[5]);
			UV2[K] = FVector2f(WetV, Humus);
			Active[K] = bActive ? 1 : 0;
			bAnyActive |= bActive;
			Wt[K] = Sub->VertexWater(GX0 + X, GY0 + Y);
			bAnyWater |= Wt[K] > 0.2f;
		}
	}
	TArray<uint8> Near = Active;
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		TArray<uint8> Prev = Near;
		for (int32 Y = 0; Y < V; ++Y)
		{
			for (int32 X = 0; X < V; ++X)
			{
				const int32 K = Y * V + X;
				if (!Prev[K] && ((X > 0 && Prev[K - 1]) || (X < V - 1 && Prev[K + 1]) || (Y > 0 && Prev[K - V]) || (Y < V - 1 && Prev[K + V])))
				{
					Near[K] = 1;
				}
			}
		}
	}
	auto Normal = [&](int32 X, int32 Y) -> FVector3f
	{
		const float HL = H[Y * V + FMath::Max(X - 1, 0)], HR = H[Y * V + FMath::Min(X + 1, V - 1)];
		const float HD = H[FMath::Max(Y - 1, 0) * V + X], HU = H[FMath::Min(Y + 1, V - 1) * V + X];
		const float SX = (FMath::Min(X + 1, V - 1) - FMath::Max(X - 1, 0)) * Spacing;
		const float SY = (FMath::Min(Y + 1, V - 1) - FMath::Max(Y - 1, 0)) * Spacing;
		return FVector3f(-(HR - HL) / SX, -(HU - HD) / SY, 1.f).GetSafeNormal();
	};

	{
		FDynamicMesh3 Mesh;
		Mesh.EnableAttributes();
		Mesh.Attributes()->SetNumUVLayers(3);
		Mesh.Attributes()->EnablePrimaryColors();
		FDynamicMeshNormalOverlay* Normals = Mesh.Attributes()->PrimaryNormals();
		FDynamicMeshColorOverlay* Colors = Mesh.Attributes()->PrimaryColors();
		FDynamicMeshUVOverlay* U0 = Mesh.Attributes()->GetUVLayer(0);
		FDynamicMeshUVOverlay* U1 = Mesh.Attributes()->GetUVLayer(1);
		FDynamicMeshUVOverlay* U2 = Mesh.Attributes()->GetUVLayer(2);
		if (bAnyActive)
		{
			TArray<int32> Map;
			Map.Init(INDEX_NONE, V * V);
			auto Vert = [&](int32 X, int32 Y) -> int32
			{
				const int32 K = Y * V + X;
				if (Map[K] == INDEX_NONE)
				{
					const float Net = Lift[K];
					const float Sink = Net >= 0.f ? 7.f * (1.f - FMath::SmoothStep(1.f, 6.f, Net)) : 7.f * (1.f - FMath::SmoothStep(0.5f, 3.f, -Net));
					const uint32 Hh = (uint32)(GX0 + X) * 73856093u ^ (uint32)(GY0 + Y) * 19349663u;
					const float JX = ((Hh & 0xFF) / 255.f - 0.5f) * 6.f, JY = (((Hh >> 8) & 0xFF) / 255.f - 0.5f) * 6.f;
					const bool bEdge = X > 0 && Y > 0 && X < Cells && Y < Cells;
					Map[K] = Mesh.AppendVertex(FVector3d(X * Spacing + (bEdge ? JX : 0.f), Y * Spacing + (bEdge ? JY : 0.f), H[K] - Sink));
					Normals->AppendElement(Normal(X, Y));
					Colors->AppendElement(Col[K]);
					U0->AppendElement(FVector2f((GX0 + X) * Spacing / 100.f, (GY0 + Y) * Spacing / 100.f));
					U1->AppendElement(UV1[K]);
					U2->AppendElement(UV2[K]);
				}
				return Map[K];
			};
			for (int32 Y = 0; Y < Cells; ++Y)
			{
				for (int32 X = 0; X < Cells; ++X)
				{
					const int32 A = Y * V + X, B = A + 1, C = A + V, D = C + 1;
					if (!(Near[A] | Near[B] | Near[C] | Near[D]))
					{
						continue;
					}
					const bool bFlip = ((X + Y) & 1) != 0;
					const int32 VA = Vert(X, Y), VB = Vert(X + 1, Y), VC = Vert(X, Y + 1), VD = Vert(X + 1, Y + 1);
					auto Tri = [&](int32 I0, int32 I1, int32 I2)
					{
						const int32 T = Mesh.AppendTriangle(I0, I2, I1);
						if (T >= 0)
						{
							Normals->SetTriangle(T, FIndex3i(I0, I2, I1));
							Colors->SetTriangle(T, FIndex3i(I0, I2, I1));
							U0->SetTriangle(T, FIndex3i(I0, I2, I1));
							U1->SetTriangle(T, FIndex3i(I0, I2, I1));
							U2->SetTriangle(T, FIndex3i(I0, I2, I1));
						}
					};
					if (bFlip) { Tri(VA, VB, VD); Tri(VA, VD, VC); }
					else       { Tri(VA, VB, VC); Tri(VB, VD, VC); }
				}
			}
		}
		VisualMesh->SetMesh(MoveTemp(Mesh));
	}

	bHasWater = bAnyWater;
	WaterMesh->SetVisibility(bAnyWater);
	if (bAnyWater || bWaterDirty)
	{
		FDynamicMesh3 Mesh;
		Mesh.EnableAttributes();
		FDynamicMeshNormalOverlay* Normals = Mesh.Attributes()->PrimaryNormals();
		FDynamicMeshUVOverlay* U0 = Mesh.Attributes()->GetUVLayer(0);
		TArray<int32> Map;
		Map.Init(INDEX_NONE, V * V);
		auto Vert = [&](int32 X, int32 Y) -> int32
		{
			const int32 K = Y * V + X;
			if (Map[K] == INDEX_NONE)
			{
				const float Z = Wt[K] > 0.2f ? H[K] + Wt[K] : H[K] - 3.f;
				Map[K] = Mesh.AppendVertex(FVector3d(X * Spacing, Y * Spacing, Z));
				Normals->AppendElement(FVector3f::UpVector);
				U0->AppendElement(FVector2f((GX0 + X) * Spacing / 100.f, (GY0 + Y) * Spacing / 100.f));
			}
			return Map[K];
		};
		for (int32 Y = 0; Y < Cells && bAnyWater; ++Y)
		{
			for (int32 X = 0; X < Cells; ++X)
			{
				const int32 A = Y * V + X, B = A + 1, C = A + V, D = C + 1;
				if (Wt[A] <= 0.2f && Wt[B] <= 0.2f && Wt[C] <= 0.2f && Wt[D] <= 0.2f)
				{
					continue;
				}
				const int32 VA = Vert(X, Y), VB = Vert(X + 1, Y), VC = Vert(X, Y + 1), VD = Vert(X + 1, Y + 1);
				for (const FIndex3i& Tri : { FIndex3i(VA, VC, VB), FIndex3i(VB, VC, VD) })
				{
					const int32 T = Mesh.AppendTriangle(Tri);
					if (T >= 0)
					{
						Normals->SetTriangle(T, Tri);
						U0->SetTriangle(T, Tri);
					}
				}
			}
		}
		WaterMesh->SetMesh(MoveTemp(Mesh));
		bWaterDirty = false;
	}

	if (bWithCollision)
	{
		if (!bCollisionBuilt)
		{
			FDynamicMesh3 Mesh;
			for (int32 Y = 0; Y < V; ++Y)
			{
				for (int32 X = 0; X < V; ++X)
				{
					Mesh.AppendVertex(FVector3d(X * Spacing, Y * Spacing, H[Y * V + X]));
				}
			}
			for (int32 Y = 0; Y < Cells; ++Y)
			{
				for (int32 X = 0; X < Cells; ++X)
				{
					const int32 A = Y * V + X, B = A + 1, C = A + V, D = C + 1;
					Mesh.AppendTriangle(A, C, B);
					Mesh.AppendTriangle(B, C, D);
				}
			}
			CollisionMesh->SetDeferredCollisionUpdatesEnabled(true, false);
			CollisionMesh->SetComplexAsSimpleCollisionEnabled(true, false);
			CollisionMesh->SetMesh(MoveTemp(Mesh));
			bCollisionBuilt = true;
		}
		else
		{
			CollisionMesh->EditMesh([&](FDynamicMesh3& Mesh)
			{
				for (int32 K = 0; K < V * V; ++K)
				{
					const FVector3d P = Mesh.GetVertex(K);
					Mesh.SetVertex(K, FVector3d(P.X, P.Y, H[K]));
				}
			}, EDynamicMeshComponentRenderUpdateMode::NoUpdate);
		}
		CollisionMesh->UpdateCollision(false);
		bCollisionDirty = false;
		if (const UWorld* World = GetWorld())
		{
			LastCollisionUpdate = World->GetTimeSeconds();
		}
	}
	bMeshDirty = false;
}
