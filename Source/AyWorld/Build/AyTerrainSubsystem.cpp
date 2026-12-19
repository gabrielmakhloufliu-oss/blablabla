#include "Build/AyTerrainSubsystem.h"
#include "Build/AyTerrainChunk.h"
#include "Components/DynamicMeshComponent.h"
#include "Build/AyCraftSave.h"
#include "AyWorld.h"
#include "LandscapeProxy.h"
#include "LandscapeHeightfieldCollisionComponent.h"
#include "LandscapeComponent.h"
#include "LandscapeNaniteComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "UObject/UObjectIterator.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"
#include "Inventory/AyResourceField.h"
#include "Chop/AyDebrisBurst.h"

static TAutoConsoleVariable<int32> CVarAyClassicShadows(TEXT("ay.Terrain.ClassicShadows"), 1,
	TEXT("Ombres des tuiles de paysage passées en rendu classique (creusées) : 1 oui, 0 non (mesures)"));
static TAutoConsoleVariable<int32> CVarAyChunkRayTracing(TEXT("ay.Terrain.ChunkRayTracing"), 1,
	TEXT("Tronçons de terrain modifiable dans la scène de lancer de rayons : 1 oui, 0 non (mesures)"));

namespace AyTerrainSubLocal
{
	constexpr int32 NG = (int32)EAyGround::Count;
	constexpr int32 MaskSize = 2048;
	constexpr float MaskTexel = 25.f;
	constexpr float CellArea = AAyTerrainChunk::Spacing * AAyTerrainChunk::Spacing;
	constexpr int32 MaxChunks = 900;
	constexpr float SimStep = 0.05f;

	constexpr float LooseTan[NG] = { 0.90f, 0.65f, 0.75f, 1.10f, 0.84f, 3.0f };
	constexpr float SituTan[NG] = { 2.2f, 1.0f, 1.4f, 4.0f, 1.8f, 1000.f };
	constexpr float SoakRate[NG] = { 0.01f, 0.08f, 0.12f, 0.001f, 0.05f, 0.f };

	int32 FloorDiv(int32 A, int32 B) { return A >= 0 ? A / B : -((-A + B - 1) / B); }

	float Hash(int32 X, int32 Y, int32 Seed)
	{
		uint32 H = (uint32)X * 374761393u + (uint32)Y * 668265263u + (uint32)Seed * 2246822519u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return (float)((H ^ (H >> 16)) & 0xFFFF) / 65535.f;
	}

	int32 ToG(float V) { return FMath::FloorToInt(V / AAyTerrainChunk::Spacing + 0.5f); }

	FORCEINLINE const uint8* CompOf(const AAyTerrainChunk* C, int32 I) { return &C->Comp[I * NG]; }
}
using namespace AyTerrainSubLocal;

EAyGroundClass UAyGroundProfile::ClassAt(const FVector2D& XY) const
{
	if (Classes.Num() != Resolution * Resolution || CellSize <= 0.f)
	{
		return EAyGroundClass::Meadow;
	}
	const int32 X = FMath::FloorToInt((XY.X - Origin.X) / CellSize);
	const int32 Y = FMath::FloorToInt((XY.Y - Origin.Y) / CellSize);
	if (X < 0 || Y < 0 || X >= Resolution || Y >= Resolution)
	{
		return EAyGroundClass::Meadow;
	}
	return (EAyGroundClass)FMath::Min<uint8>(Classes[Y * Resolution + X], (uint8)EAyGroundClass::Rocky);
}

UAyTerrainSubsystem* UAyTerrainSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UAyTerrainSubsystem>() : nullptr;
}

bool UAyTerrainSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UAyTerrainSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAyTerrainSubsystem, STATGROUP_Tickables);
}

void UAyTerrainSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Profile = LoadObject<UAyGroundProfile>(nullptr, TEXT("/Game/Environment/Landscape/DA_GroundProfile.DA_GroundProfile"));
	MaskTexture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Environment/Landscape/T_DigMask.T_DigMask"));
	TerrainMPC = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Environment/Landscape/MPC_Terrain.MPC_Terrain"));
	RefreshLandscapes();
	if (Landscapes.Num() == 0)
	{
		return;
	}
	MaskData.SetNumZeroed(MaskSize * MaskSize);
	FVector2D Center(0.0, 0.0);
	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(&InWorld, 0))
	{
		Center = FVector2D(Pawn->GetActorLocation());
	}
	RecenterMask(Center);
	bStarted = true;
	UE_LOG(LogAyWorld, Log, TEXT("Terrain modifiable : %d tuiles de paysage, profil %s, masque %s"), Landscapes.Num(),
		Profile ? TEXT("chargé") : TEXT("absent"), MaskTexture ? TEXT("chargé") : TEXT("absent"));
}

void UAyTerrainSubsystem::Deinitialize()
{
	if (MaskTexture && MaskData.Num() > 0)
	{
		FMemory::Memzero(MaskData.GetData(), MaskData.Num());
		MaskDirty = FIntRect(0, 0, MaskSize, MaskSize);
		bMaskDirty = true;
		UploadMask();
	}
	Super::Deinitialize();
}

void UAyTerrainSubsystem::RefreshLandscapes()
{
	Landscapes.Reset();
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ALandscapeProxy> It(World); It; ++It)
		{
			Landscapes.Add(*It);
		}
	}
}

bool UAyTerrainSubsystem::SampleLandscape(const FVector2D& XY, float& OutZ) const
{
	static int32 LastHit = 0;
	const FVector P(XY.X, XY.Y, 0.0);
	for (int32 K = 0; K < Landscapes.Num(); ++K)
	{
		const int32 I = (LastHit + K) % Landscapes.Num();
		const ALandscapeProxy* L = Landscapes[I];
		if (!L)
		{
			continue;
		}
		const FBox B = L->GetComponentsBoundingBox(false, true);
		if (XY.X < B.Min.X || XY.X > B.Max.X || XY.Y < B.Min.Y || XY.Y > B.Max.Y)
		{
			continue;
		}
		if (const TOptional<float> H = L->GetHeightAtLocation(P, EHeightfieldSource::Complex))
		{
			OutZ = H.GetValue();
			LastHit = I;
			return true;
		}
	}
	return false;
}

bool UAyTerrainSubsystem::GetLandscapeHeight(const FVector2D& XY, float& OutZ) const
{
	return SampleLandscape(XY, OutZ);
}

EAyGround UAyTerrainSubsystem::Strata(EAyGroundClass Class, float D, uint8 NoiseByte, bool* bHumus)
{
	const float N = NoiseByte / 255.f;
	if (bHumus) { *bHumus = false; }
	switch (Class)
	{
	case EAyGroundClass::Dune:
		return D < 350.f + N * 150.f ? EAyGround::Sand : EAyGround::Rock;
	case EAyGroundClass::DryEarth:
		if (D < 70.f + N * 40.f) { return EAyGround::Soil; }
		return D < 200.f + N * 60.f ? EAyGround::Clay : EAyGround::Rock;
	case EAyGroundClass::Taiga:
		if (D < 40.f + N * 25.f) { return EAyGround::Snow; }
		if (D < 140.f + N * 50.f) { return EAyGround::Soil; }
		return D < 260.f + N * 80.f ? EAyGround::Gravel : EAyGround::Rock;
	case EAyGroundClass::Shore:
		if (D < 100.f + N * 60.f) { return N > 0.5f ? EAyGround::Sand : EAyGround::Gravel; }
		return D < 240.f ? EAyGround::Gravel : EAyGround::Rock;
	case EAyGroundClass::Rocky:
		return D < 8.f ? EAyGround::Gravel : EAyGround::Rock;
	default:
		if (D < 30.f + N * 15.f)
		{
			if (bHumus) { *bHumus = true; }
			return EAyGround::Soil;
		}
		if (D < 140.f + N * 80.f) { return D > 110.f && N > 0.72f ? EAyGround::Clay : EAyGround::Soil; }
		return D < 280.f + N * 120.f ? EAyGround::Gravel : EAyGround::Rock;
	}
}

AAyTerrainChunk* UAyTerrainSubsystem::FindChunk(FIntPoint Coord) const
{
	const TObjectPtr<AAyTerrainChunk>* C = Chunks.Find(Coord);
	return C ? C->Get() : nullptr;
}

bool UAyTerrainSubsystem::FindVertex(int32 GX, int32 GY, AAyTerrainChunk*& OutChunk, int32& OutIndex) const
{
	const int32 CX = FloorDiv(GX, AAyTerrainChunk::Cells), CY = FloorDiv(GY, AAyTerrainChunk::Cells);
	OutChunk = FindChunk(FIntPoint(CX, CY));
	if (!OutChunk)
	{
		return false;
	}
	OutIndex = AAyTerrainChunk::Index(GX - CX * AAyTerrainChunk::Cells, GY - CY * AAyTerrainChunk::Cells);
	return true;
}

AAyTerrainChunk* UAyTerrainSubsystem::EnsureChunk(FIntPoint Coord)
{
	if (AAyTerrainChunk* Existing = FindChunk(Coord))
	{
		return Existing;
	}
	UWorld* World = GetWorld();
	if (!World || Chunks.Num() >= MaxChunks || Landscapes.Num() == 0)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	AAyTerrainChunk* Chunk = World->SpawnActor<AAyTerrainChunk>(AAyTerrainChunk::StaticClass(), FTransform::Identity, Params);
	if (!Chunk)
	{
		return nullptr;
	}
	if (!Chunk->Initialize(this, Coord))
	{
		Chunk->Destroy();
		return nullptr;
	}
	if (CVarAyChunkRayTracing.GetValueOnGameThread() == 0)
	{
		TInlineComponentArray<UDynamicMeshComponent*> RT(Chunk);
		for (UDynamicMeshComponent* M : RT) { M->SetEnableRaytracing(false); }
	}
	static UMaterialInterface* VisualMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Landscape/M_TerrainEdit.M_TerrainEdit"));
	static UMaterialInterface* WaterMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Water/M_PondWater.M_PondWater"));
	TInlineComponentArray<UDynamicMeshComponent*> Meshes(Chunk);
	for (UDynamicMeshComponent* M : Meshes)
	{
		if (M->GetFName() == TEXT("Visual") && VisualMat) { M->SetMaterial(0, VisualMat); }
		if (M->GetFName() == TEXT("Water") && WaterMat) { M->SetMaterial(0, WaterMat); }
	}
	const FVector2D O = Chunk->Origin();
	const FBox2D Rect(O, O + FVector2D(AAyTerrainChunk::Size, AAyTerrainChunk::Size));
	for (ALandscapeProxy* L : Landscapes)
	{
		if (!L) { continue; }
		TInlineComponentArray<ULandscapeHeightfieldCollisionComponent*> Cols(L);
		for (ULandscapeHeightfieldCollisionComponent* C : Cols)
		{
			const FBox B = C->Bounds.GetBox();
			if (B.Max.X >= Rect.Min.X && B.Min.X <= Rect.Max.X && B.Max.Y >= Rect.Min.Y && B.Min.Y <= Rect.Max.Y)
			{
				Chunk->LandscapeCollision.Add(C);
			}
		}
	}
	const FVector Center(O.X + AAyTerrainChunk::Size * 0.5, O.Y + AAyTerrainChunk::Size * 0.5, Chunk->H0[AAyTerrainChunk::Index(32, 32)]);
	for (TActorIterator<AWaterBody> It(World); It; ++It)
	{
		const UWaterBodyComponent* WB = It->GetWaterBodyComponent();
		if (!WB) { continue; }
		const FBox B = WB->Bounds.GetBox().ExpandBy(1000.f);
		if (!B.IsInsideXY(Center)) { continue; }
		FVector Surf, N, Vel;
		float Depth = 0.f;
		if (WB->GetWaterSurfaceInfoAtLocation(Center, Surf, N, Vel, Depth, false) && FMath::Abs(Surf.Z - Center.Z) < 350.f)
		{
			Chunk->WaterTable = FMath::Max(Chunk->WaterTable, (float)Surf.Z - 15.f);
		}
	}
	Chunks.Add(Coord, Chunk);
	return Chunk;
}

void UAyTerrainSubsystem::EnsureChunksAround(const FVector2D& Center, float Radius)
{
	const int32 X0 = FMath::FloorToInt((Center.X - Radius) / AAyTerrainChunk::Size), X1 = FMath::FloorToInt((Center.X + Radius) / AAyTerrainChunk::Size);
	const int32 Y0 = FMath::FloorToInt((Center.Y - Radius) / AAyTerrainChunk::Size), Y1 = FMath::FloorToInt((Center.Y + Radius) / AAyTerrainChunk::Size);
	for (int32 Y = Y0; Y <= Y1; ++Y)
	{
		for (int32 X = X0; X <= X1; ++X)
		{
			EnsureChunk(FIntPoint(X, Y));
		}
	}
}

bool UAyTerrainSubsystem::IsCovered(const FVector2D& XY) const
{
	return FindChunk(FIntPoint(FMath::FloorToInt(XY.X / AAyTerrainChunk::Size), FMath::FloorToInt(XY.Y / AAyTerrainChunk::Size))) != nullptr;
}

float UAyTerrainSubsystem::VertexHeight(int32 GX, int32 GY) const
{
	AAyTerrainChunk* C;
	int32 I;
	if (FindVertex(GX, GY, C, I))
	{
		return C->H0[I] - C->Cut[I] + C->Loose[I];
	}
	constexpr int32 N = AAyTerrainChunk::Cells;
	const int32 CX = FloorDiv(GX, N), CY = FloorDiv(GY, N);
	const int32 LX = GX - CX * N, LY = GY - CY * N;
	if (LX == 0)
	{
		if (const AAyTerrainChunk* L = FindChunk(FIntPoint(CX - 1, CY))) { return L->SkirtH0[LY]; }
		if (LY == 0) { if (const AAyTerrainChunk* LD = FindChunk(FIntPoint(CX - 1, CY - 1))) { return LD->SkirtH0[N]; } }
	}
	if (LY == 0)
	{
		if (const AAyTerrainChunk* D = FindChunk(FIntPoint(CX, CY - 1))) { return D->SkirtH0[N + 1 + LX]; }
	}
	float Z = 0.f;
	SampleLandscape(FVector2D(GX * AAyTerrainChunk::Spacing, GY * AAyTerrainChunk::Spacing), Z);
	return Z;
}

void UAyTerrainSubsystem::LooseWeights(const AAyTerrainChunk* C, int32 I, float OutW[NG]) const
{
	const uint8* P = CompOf(C, I);
	float Sum = 0.f;
	for (int32 g = 0; g < NG; ++g) { OutW[g] = P[g]; Sum += P[g]; }
	if (Sum <= 0.f) { for (int32 g = 0; g < NG; ++g) { OutW[g] = g == 0 ? 1.f : 0.f; } return; }
	for (int32 g = 0; g < NG; ++g) { OutW[g] /= Sum; }
}

void UAyTerrainSubsystem::VertexSurface(int32 GX, int32 GY, float OutW[NG], float& OutWet, float& OutHumus, bool& bOutActive) const
{
	AAyTerrainChunk* C;
	int32 I;
	for (int32 g = 0; g < NG; ++g) { OutW[g] = 0.f; }
	OutWet = 0.f;
	OutHumus = 0.f;
	bOutActive = false;
	if (!FindVertex(GX, GY, C, I))
	{
		OutW[0] = 1.f;
		return;
	}
	bool bHumus = false;
	const EAyGround Situ = Strata((EAyGroundClass)C->Class[I], C->Cut[I], C->Noise[I], &bHumus);
	float LW[NG];
	LooseWeights(C, I, LW);
	const float A = FMath::Clamp(C->Loose[I] / 3.f, 0.f, 1.f);
	for (int32 g = 0; g < NG; ++g)
	{
		OutW[g] = LW[g] * A + (g == (int32)Situ ? 1.f - A : 0.f);
	}
	OutWet = C->Wet[I];
	OutHumus = bHumus ? 1.f - A : 0.f;
	bOutActive = C->Cut[I] > 1.f || C->Loose[I] > 1.5f;
}

float UAyTerrainSubsystem::VertexLift(int32 GX, int32 GY) const
{
	AAyTerrainChunk* C;
	int32 I;
	return FindVertex(GX, GY, C, I) ? C->Loose[I] - C->Cut[I] : 0.f;
}

float UAyTerrainSubsystem::VertexWater(int32 GX, int32 GY) const
{
	AAyTerrainChunk* C;
	int32 I;
	return FindVertex(GX, GY, C, I) ? C->Water[I] : 0.f;
}

bool UAyTerrainSubsystem::GetSurfaceHeight(const FVector2D& XY, float& OutZ) const
{
	if (!IsCovered(XY))
	{
		return false;
	}
	const float FX = XY.X / AAyTerrainChunk::Spacing, FY = XY.Y / AAyTerrainChunk::Spacing;
	const int32 X = FMath::FloorToInt(FX), Y = FMath::FloorToInt(FY);
	const float TX = FX - X, TY = FY - Y;
	const float H00 = VertexHeight(X, Y), H10 = VertexHeight(X + 1, Y), H01 = VertexHeight(X, Y + 1), H11 = VertexHeight(X + 1, Y + 1);
	OutZ = FMath::Lerp(FMath::Lerp(H00, H10, TX), FMath::Lerp(H01, H11, TX), TY);
	return true;
}

EAyGround UAyTerrainSubsystem::GetSurfaceGround(const FVector& Point) const
{
	const int32 GX = ToG(Point.X), GY = ToG(Point.Y);
	AAyTerrainChunk* C;
	int32 I;
	if (FindVertex(GX, GY, C, I))
	{
		float W[NG], Wet, Humus;
		bool bActive;
		VertexSurface(GX, GY, W, Wet, Humus, bActive);
		int32 Best = 0;
		for (int32 g = 1; g < NG; ++g) { if (W[g] > W[Best]) { Best = g; } }
		return (EAyGround)Best;
	}
	switch (Profile ? Profile->ClassAt(FVector2D(Point)) : EAyGroundClass::Meadow)
	{
	case EAyGroundClass::Dune:  return EAyGround::Sand;
	case EAyGroundClass::Shore: return EAyGround::Gravel;
	case EAyGroundClass::Rocky: return EAyGround::Rock;
	case EAyGroundClass::Taiga: return EAyGround::Snow;
	default:                    return EAyGround::Soil;
	}
}

float UAyTerrainSubsystem::GetWaterDepth(const FVector& Point) const
{
	return VertexWater(ToG(Point.X), ToG(Point.Y));
}

bool UAyTerrainSubsystem::IsTerrainComponent(const UPrimitiveComponent* Component) const
{
	const AActor* Owner = Component ? Component->GetOwner() : nullptr;
	return Owner && (Owner->IsA<ALandscapeProxy>() || Owner->IsA<AAyTerrainChunk>());
}

bool UAyTerrainSubsystem::TraceTerrain(const FVector& Start, const FVector& End, FHitResult& OutHit, const AActor* Ignore) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AyTerrainTrace), false, Ignore);
	for (int32 Attempt = 0; Attempt < 4; ++Attempt)
	{
		if (!World->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Query))
		{
			return false;
		}
		UPrimitiveComponent* Comp = OutHit.GetComponent();
		if (Comp && Comp->GetOwner() && Comp->GetOwner()->IsA<ALandscapeProxy>())
		{
			float Z;
			if (GetSurfaceHeight(FVector2D(OutHit.ImpactPoint), Z) && Z < OutHit.ImpactPoint.Z - 3.f)
			{
				Query.AddIgnoredComponent(Comp);
				continue;
			}
			return true;
		}
		return IsTerrainComponent(Comp);
	}
	return false;
}

void UAyTerrainSubsystem::AddLoose(AAyTerrainChunk* C, int32 I, float Amount, const float W[NG])
{
	if (Amount <= 0.f)
	{
		return;
	}
	const float Old = C->Loose[I];
	const float New = Old + Amount;
	uint8* P = &C->Comp[I * NG];
	float OldW[NG];
	LooseWeights(C, I, OldW);
	if (Old <= 0.01f)
	{
		for (int32 g = 0; g < NG; ++g) { OldW[g] = W[g]; }
	}
	int32 Sum = 0;
	for (int32 g = 0; g < NG; ++g)
	{
		const float V = (OldW[g] * Old + W[g] * Amount) / New;
		P[g] = (uint8)FMath::Clamp(FMath::RoundToInt(V * 255.f), 0, 255);
		Sum += P[g];
	}
	if (Sum == 0) { P[0] = 255; }
	C->Loose[I] = New;
}

void UAyTerrainSubsystem::MarkDirty(const FVector2D& Center, float Radius, bool bSettle)
{
	++ChangeCounter;
	const int32 X0 = FMath::FloorToInt((Center.X - Radius) / AAyTerrainChunk::Size), X1 = FMath::FloorToInt((Center.X + Radius) / AAyTerrainChunk::Size);
	const int32 Y0 = FMath::FloorToInt((Center.Y - Radius) / AAyTerrainChunk::Size), Y1 = FMath::FloorToInt((Center.Y + Radius) / AAyTerrainChunk::Size);
	for (int32 Y = Y0; Y <= Y1; ++Y)
	{
		for (int32 X = X0; X <= X1; ++X)
		{
			if (AAyTerrainChunk* C = FindChunk(FIntPoint(X, Y)))
			{
				C->bMeshDirty = true;
				C->bCollisionDirty = true;
				C->LastEditTime = GetWorld()->GetTimeSeconds();
				if (bSettle)
				{
					Settling.Add(C->Coord);
					QuietCount.Add(C->Coord, 0);
				}
				if (C->WaterTable > -1e6f || C->bHasWater)
				{
					Watery.Add(C->Coord);
				}
			}
		}
	}
}

FAyGroundVolumes UAyTerrainSubsystem::Dig(const FVector& Point, const FVector& Direction, float Liters, float Radius, bool bCanDigRock, bool& bHitRock)
{
	FAyGroundVolumes Out;
	bHitRock = false;
	if (!bStarted)
	{
		return Out;
	}
	const FVector2D C2(Point);
	EnsureChunksAround(C2, Radius * 1.4f + 150.f);
	if (!IsCovered(C2))
	{
		return Out;
	}
	FVector2D Fwd(Direction.X, Direction.Y);
	Fwd = Fwd.IsNearlyZero() ? FVector2D(1.f, 0.f) : Fwd.GetSafeNormal();
	const FVector2D Side(-Fwd.Y, Fwd.X);
	const int32 Seed = FMath::Rand();
	const FVector2D Off = Fwd * Radius * 0.15f;
	const int32 R = FMath::CeilToInt(Radius * 1.4f / AAyTerrainChunk::Spacing);
	const int32 CGX = ToG(Point.X), CGY = ToG(Point.Y);
	struct FV { AAyTerrainChunk* C; int32 I; float W; };
	TArray<FV> Verts;
	float SumW = 0.f;
	for (int32 DY = -R; DY <= R; ++DY)
	{
		for (int32 DX = -R; DX <= R; ++DX)
		{
			AAyTerrainChunk* C;
			int32 I;
			if (!FindVertex(CGX + DX, CGY + DY, C, I))
			{
				continue;
			}
			const FVector2D P = FVector2D((CGX + DX) * AAyTerrainChunk::Spacing, (CGY + DY) * AAyTerrainChunk::Spacing) - C2 - Off;
			const float A = FVector2D::DotProduct(P, Fwd) / 1.25f, B = FVector2D::DotProduct(P, Side);
			const float D2 = (A * A + B * B) / (Radius * Radius);
			if (D2 > 2.f)
			{
				continue;
			}
			const float W = FMath::Exp(-2.4f * D2) * (0.65f + 0.7f * Hash(CGX + DX, CGY + DY, Seed));
			Verts.Add({ C, I, W });
			SumW += W;
		}
	}
	if (SumW <= 0.f)
	{
		return Out;
	}
	const float K = FMath::Min(Liters * 1000.f / (SumW * CellArea), Radius * 0.8f);
	for (const FV& V : Verts)
	{
		AAyTerrainChunk* C = V.C;
		const int32 I = V.I;
		float Remove = K * V.W;
		const float FromLoose = FMath::Min(C->Loose[I], Remove);
		if (FromLoose > 0.f)
		{
			float LW[NG];
			LooseWeights(C, I, LW);
			for (int32 g = 0; g < NG; ++g) { Out.Liters[g] += LW[g] * FromLoose * CellArea / 1000.f; }
			C->Loose[I] -= FromLoose;
			Remove -= FromLoose;
		}
		for (int32 Guard = 0; Remove > 0.01f && Guard < 60; ++Guard)
		{
			const EAyGround G = Strata((EAyGroundClass)C->Class[I], C->Cut[I], C->Noise[I]);
			float Cost = 1.f;
			if (G == EAyGround::Rock)
			{
				if (!bCanDigRock) { bHitRock = true; break; }
				Cost = 1.f / 0.35f;
			}
			const float Step = FMath::Min(Remove / Cost, 5.f);
			if (C->Cut[I] + Step > 900.f) { break; }
			C->Cut[I] += Step;
			Out.Liters[(int32)G] += Step * CellArea / 1000.f;
			Remove -= Step * Cost;
		}
	}
	MarkDirty(C2, Radius * 1.5f + AAyTerrainChunk::Spacing, true);
	HideFoliage(C2, Radius * 2.4f);
	UseClassicLandscape(C2, Radius * 2.f);
	return Out;
}

int32 UAyTerrainSubsystem::RepairDisasterDamage()
{
	TSet<FIntPoint> Seeds = DisasterChunks;
	for (const auto& Pair : Chunks)
	{
		const AAyTerrainChunk* C = Pair.Value;
		if (!C) { continue; }
		for (const float V : C->Cut)
		{
			if (V > 950.f) { Seeds.Add(Pair.Key); break; }
		}
	}
	auto Modified = [this](const FIntPoint& P)
	{
		const AAyTerrainChunk* C = FindChunk(P);
		if (!C) { return false; }
		for (int32 I = 0; I < C->Cut.Num(); ++I)
		{
			if (C->Cut[I] > 0.05f || C->Loose[I] > 0.05f) { return true; }
		}
		return false;
	};
	TSet<FIntPoint> Reset;
	TArray<TPair<FIntPoint, int32>> Open;
	for (const FIntPoint& S : Seeds) { Open.Add(TPair<FIntPoint, int32>(S, 0)); Reset.Add(S); }
	while (Open.Num() > 0)
	{
		const TPair<FIntPoint, int32> Cur = Open.Pop();
		if (Cur.Value >= 6) { continue; }
		for (int32 DY = -1; DY <= 1; ++DY)
		{
			for (int32 DX = -1; DX <= 1; ++DX)
			{
				const FIntPoint N(Cur.Key.X + DX, Cur.Key.Y + DY);
				if (!Reset.Contains(N) && Modified(N))
				{
					Reset.Add(N);
					Open.Add(TPair<FIntPoint, int32>(N, Cur.Value + 1));
				}
			}
		}
	}
	for (const FIntPoint& P : Reset)
	{
		if (AAyTerrainChunk* C = FindChunk(P))
		{
			for (int32 I = 0; I < C->Cut.Num(); ++I)
			{
				C->Cut[I] = 0.f;
				C->Loose[I] = 0.f;
				C->Water[I] = 0.f;
				C->Wet[I] = 0.f;
			}
			C->bHasWater = false;
			UpdateMask(C);
			Settling.Remove(P);
			QuietCount.Remove(P);
			Watery.Remove(P);
			PendingCollision.Remove(P);
			Chunks.Remove(P);
			C->Destroy();
		}
	}
	++ChangeCounter;
	bMaskDirty = true;
	MaskDirty = FIntRect(0, 0, MaskSize, MaskSize);
	DisasterChunks.Reset();
	UE_LOG(LogAyWorld, Log, TEXT("Terrain : %d tronçons remis à plat après les cataclysmes"), Reset.Num());
	return Reset.Num();
}

void UAyTerrainSubsystem::SetMaskFocus(const FVector2D& XY, float Seconds)
{
	if (const UWorld* World = GetWorld())
	{
		MaskFocus = XY;
		MaskFocusUntil = World->GetTimeSeconds() + Seconds;
	}
}

void UAyTerrainSubsystem::Sculpt(const FBox2D& Area, TFunctionRef<void(const FVector2D& XY, float& OutCut, float& OutRaise)> ShapeFn, EAyGround RaiseGround)
{
	if (!bStarted || !Area.bIsValid)
	{
		return;
	}
	const FVector2D C2 = Area.GetCenter();
	const float Half = Area.GetExtent().GetMax();
	EnsureChunksAround(C2, Half + AAyTerrainChunk::Spacing * 2.f);
	float W1[NG] = {};
	W1[(int32)RaiseGround] = 1.f;
	const int32 GX0 = ToG(Area.Min.X), GX1 = ToG(Area.Max.X), GY0 = ToG(Area.Min.Y), GY1 = ToG(Area.Max.Y);
	bool bAny = false;
	for (int32 GY = GY0; GY <= GY1; ++GY)
	{
		for (int32 GX = GX0; GX <= GX1; ++GX)
		{
			AAyTerrainChunk* C;
			int32 I;
			if (!FindVertex(GX, GY, C, I))
			{
				continue;
			}
			float WantCut = 0.f, Raise = 0.f;
			ShapeFn(FVector2D(GX * AAyTerrainChunk::Spacing, GY * AAyTerrainChunk::Spacing), WantCut, Raise);
			WantCut = FMath::Min(WantCut, 3500.f);
			if (WantCut > C->Cut[I] + 0.5f || Raise > 0.5f)
			{
				DisasterChunks.Add(C->Coord);
				C->WaterTable = -UE_BIG_NUMBER;
			}
			if (WantCut > C->Cut[I] + 0.5f)
			{
				C->Cut[I] = WantCut;
				C->Loose[I] = 0.f;
				C->Water[I] = 0.f;
				C->Wet[I] = 0.f;
				bAny = true;
			}
			if (Raise > 0.5f)
			{
				AddLoose(C, I, Raise, W1);
				bAny = true;
			}
		}
	}
	if (!bAny)
	{
		return;
	}
	MarkDirty(C2, Half + AAyTerrainChunk::Spacing, true);
	HideFoliage(C2, Half * 1.2f);
	UseClassicLandscape(C2, Half);
}

void UAyTerrainSubsystem::Deposit(EAyGround Ground, const FVector& Point, float Liters, float Radius)
{
	if (!bStarted)
	{
		return;
	}
	const FVector2D C2(Point);
	const float Spread = FMath::Pow(3.f * Liters * 1000.f / (PI * LooseTan[(int32)Ground]), 1.f / 3.f);
	EnsureChunksAround(C2, Radius + Spread + 200.f);
	if (!IsCovered(C2))
	{
		return;
	}
	float W1[NG] = {};
	W1[(int32)Ground] = 1.f;
	const int32 R = FMath::CeilToInt(Radius * 1.4f / AAyTerrainChunk::Spacing);
	const int32 CGX = ToG(Point.X), CGY = ToG(Point.Y);
	const int32 Seed = FMath::Rand();
	struct FV { AAyTerrainChunk* C; int32 I; float W; };
	TArray<FV> Verts;
	float SumW = 0.f;
	for (int32 DY = -R; DY <= R; ++DY)
	{
		for (int32 DX = -R; DX <= R; ++DX)
		{
			AAyTerrainChunk* C;
			int32 I;
			if (!FindVertex(CGX + DX, CGY + DY, C, I)) { continue; }
			const float D2 = (DX * DX + DY * DY) * CellArea / (Radius * Radius);
			if (D2 > 2.f) { continue; }
			const float W = FMath::Exp(-2.f * D2) * (0.8f + 0.4f * Hash(CGX + DX, CGY + DY, Seed));
			Verts.Add({ C, I, W });
			SumW += W;
		}
	}
	if (SumW <= 0.f)
	{
		return;
	}
	const float K = Liters * 1000.f / (SumW * CellArea);
	for (const FV& V : Verts)
	{
		AddLoose(V.C, V.I, K * V.W, W1);
		if (Ground == EAyGround::Snow) { V.C->Wet[V.I] = 0.f; }
	}
	MarkDirty(C2, Radius * 1.5f + AAyTerrainChunk::Spacing, true);
	HideFoliage(C2, Radius * 1.2f);
}

float UAyTerrainSubsystem::Flatten(const FVector& Point, float Radius, float TargetZ, float MaxStep, EAyGround FillGround, float FillLiters, FAyGroundVolumes& Removed)
{
	if (!bStarted)
	{
		return 0.f;
	}
	const FVector2D C2(Point);
	EnsureChunksAround(C2, Radius + 200.f);
	const int32 R = FMath::CeilToInt(Radius / AAyTerrainChunk::Spacing);
	const int32 CGX = ToG(Point.X), CGY = ToG(Point.Y);
	float FillBudget = FillLiters * 1000.f / CellArea;
	float Used = 0.f;
	float W1[NG] = {};
	W1[(int32)FillGround] = 1.f;
	for (int32 DY = -R; DY <= R; ++DY)
	{
		for (int32 DX = -R; DX <= R; ++DX)
		{
			AAyTerrainChunk* C;
			int32 I;
			if (!FindVertex(CGX + DX, CGY + DY, C, I)) { continue; }
			const float D = FMath::Sqrt((float)(DX * DX + DY * DY)) * AAyTerrainChunk::Spacing / Radius;
			if (D > 1.f) { continue; }
			const float W = 1.f - FMath::SmoothStep(0.55f, 1.f, D);
			const float H = C->H0[I] - C->Cut[I] + C->Loose[I];
			const float Diff = H - TargetZ;
			if (Diff > 0.3f)
			{
				float Remove = FMath::Min(Diff, MaxStep) * W;
				const float FromLoose = FMath::Min(C->Loose[I], Remove);
				if (FromLoose > 0.f)
				{
					float LW[NG];
					LooseWeights(C, I, LW);
					for (int32 g = 0; g < NG; ++g) { Removed.Liters[g] += LW[g] * FromLoose * CellArea / 1000.f; }
					C->Loose[I] -= FromLoose;
					Remove -= FromLoose;
				}
				if (Remove > 0.f)
				{
					const EAyGround G = Strata((EAyGroundClass)C->Class[I], C->Cut[I], C->Noise[I]);
					if (G != EAyGround::Rock)
					{
						C->Cut[I] += Remove;
						Removed.Liters[(int32)G] += Remove * CellArea / 1000.f;
					}
				}
			}
			else if (Diff < -0.3f && FillBudget > 0.f)
			{
				const float Add = FMath::Min3(-Diff, MaxStep, FillBudget) * W;
				AddLoose(C, I, Add, W1);
				FillBudget -= Add;
				Used += Add * CellArea / 1000.f;
			}
		}
	}
	MarkDirty(C2, Radius + AAyTerrainChunk::Spacing, false);
	HideFoliage(C2, Radius);
	UseClassicLandscape(C2, Radius);
	return Used;
}

void UAyTerrainSubsystem::AddWater(const FVector& Point, float Liters, float Radius)
{
	if (!bStarted)
	{
		return;
	}
	const FVector2D C2(Point);
	EnsureChunksAround(C2, Radius + 200.f);
	const int32 R = FMath::CeilToInt(Radius / AAyTerrainChunk::Spacing);
	const int32 CGX = ToG(Point.X), CGY = ToG(Point.Y);
	TArray<TPair<AAyTerrainChunk*, int32>> Verts;
	for (int32 DY = -R; DY <= R; ++DY)
	{
		for (int32 DX = -R; DX <= R; ++DX)
		{
			AAyTerrainChunk* C;
			int32 I;
			if (DX * DX + DY * DY <= R * R && FindVertex(CGX + DX, CGY + DY, C, I))
			{
				Verts.Add({ C, I });
			}
		}
	}
	if (Verts.Num() == 0)
	{
		return;
	}
	const float Each = Liters * 1000.f / (Verts.Num() * CellArea);
	for (const auto& V : Verts)
	{
		V.Key->Water[V.Value] += Each;
		V.Key->bHasWater = true;
		Watery.Add(V.Key->Coord);
	}
	MarkDirty(C2, Radius + AAyTerrainChunk::Spacing, false);
}

float UAyTerrainSubsystem::TakeWater(const FVector& Point, float Liters, float Radius)
{
	const int32 R = FMath::CeilToInt(Radius / AAyTerrainChunk::Spacing);
	const int32 CGX = ToG(Point.X), CGY = ToG(Point.Y);
	float Want = Liters * 1000.f / CellArea;
	float Got = 0.f;
	for (int32 Pass = 0; Pass < 4 && Want > 0.01f; ++Pass)
	{
		for (int32 DY = -R; DY <= R && Want > 0.01f; ++DY)
		{
			for (int32 DX = -R; DX <= R && Want > 0.01f; ++DX)
			{
				AAyTerrainChunk* C;
				int32 I;
				if (DX * DX + DY * DY > R * R || !FindVertex(CGX + DX, CGY + DY, C, I) || C->Water[I] <= 0.5f) { continue; }
				const float T = FMath::Min(C->Water[I] * 0.5f, Want);
				C->Water[I] -= T;
				Want -= T;
				Got += T;
				C->bMeshDirty = true;
				Watery.Add(C->Coord);
			}
		}
	}
	return Got * CellArea / 1000.f;
}

void UAyTerrainSubsystem::ExportChunks(TArray<FAyChunkSave>& Out) const
{
	for (const auto& Pair : Chunks)
	{
		const AAyTerrainChunk* C = Pair.Value;
		if (!C)
		{
			continue;
		}
		bool bUsed = false;
		for (int32 I = 0; I < C->Cut.Num() && !bUsed; ++I)
		{
			bUsed = C->Cut[I] > 0.05f || C->Loose[I] > 0.05f || C->Water[I] > 0.05f;
		}
		if (!bUsed)
		{
			continue;
		}
		FAyChunkSave& S = Out.AddDefaulted_GetRef();
		S.Coord = C->Coord;
		S.Cut = C->Cut;
		S.Loose = C->Loose;
		S.Water = C->Water;
		S.Wet = C->Wet;
		S.Comp = C->Comp;
	}
}

void UAyTerrainSubsystem::ImportChunk(const FAyChunkSave& In)
{
	AAyTerrainChunk* C = EnsureChunk(In.Coord);
	constexpr int32 N = AAyTerrainChunk::Cells * AAyTerrainChunk::Cells;
	if (!C || In.Cut.Num() != N || In.Loose.Num() != N || In.Comp.Num() != N * NG)
	{
		return;
	}
	C->Cut = In.Cut;
	C->Loose = In.Loose;
	if (In.Water.Num() == N) { C->Water = In.Water; }
	if (In.Wet.Num() == N) { C->Wet = In.Wet; }
	C->Comp = In.Comp;
	C->bMeshDirty = true;
	C->bCollisionDirty = true;
	C->bWaterDirty = true;
	bool bDug = false, bWater = false;
	for (int32 I = 0; I < N; ++I)
	{
		bDug |= C->Cut[I] - C->Loose[I] > 2.f;
		bWater |= C->Water[I] > 0.05f;
	}
	if (bWater || C->WaterTable > -1e6f) { C->bHasWater = bWater; Watery.Add(C->Coord); }
	const FVector2D Center = C->Origin() + FVector2D(AAyTerrainChunk::Size * 0.5f);
	if (bDug) { UseClassicLandscape(Center, AAyTerrainChunk::Size * 0.75f); }
	HideFoliage(Center, AAyTerrainChunk::Size * 0.75f);
}

float UAyTerrainSubsystem::ReposeTan(const AAyTerrainChunk* C, int32 I) const
{
	if (C->Loose[I] > 0.5f)
	{
		float LW[NG];
		LooseWeights(C, I, LW);
		float T = 0.f;
		for (int32 g = 0; g < NG; ++g) { T += LW[g] * LooseTan[g]; }
		if (C->Wet[I] > 0.6f) { T = FMath::Lerp(T, 0.35f, LW[0] * (C->Wet[I] - 0.6f) / 0.4f); }
		return T;
	}
	return SituTan[(int32)Strata((EAyGroundClass)C->Class[I], C->Cut[I], C->Noise[I])];
}

void UAyTerrainSubsystem::Settle(AAyTerrainChunk* Chunk, float& OutMoved)
{
	constexpr int32 N = AAyTerrainChunk::Cells;
	static const int32 DXs[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int32 DYs[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	const int32 GX0 = Chunk->Coord.X * N, GY0 = Chunk->Coord.Y * N;
	TSet<FIntPoint> Grow;
	static int32 Pass = 0;
	++Pass;
	const bool bRev = (Pass & 1) != 0;
	for (int32 YY = 0; YY < N; ++YY)
	{
		const int32 Y = bRev ? N - 1 - YY : YY;
		for (int32 XX = 0; XX < N; ++XX)
		{
			const int32 X = bRev ? N - 1 - XX : XX;
			const int32 I = AAyTerrainChunk::Index(X, Y);
			const float Hv = Chunk->H0[I] - Chunk->Cut[I] + Chunk->Loose[I];
			const float Tan = ReposeTan(Chunk, I);
			if (Tan > 50.f)
			{
				continue;
			}
			AAyTerrainChunk* NC[8];
			int32 NI[8];
			float Want[8];
			float Total = 0.f;
			for (int32 K = 0; K < 8; ++K)
			{
				Want[K] = 0.f;
				NC[K] = nullptr;
				const int32 GX = GX0 + X + DXs[K], GY = GY0 + Y + DYs[K];
				const int32 LX = X + DXs[K], LY = Y + DYs[K];
				if (LX >= 0 && LY >= 0 && LX < N && LY < N)
				{
					NC[K] = Chunk;
					NI[K] = AAyTerrainChunk::Index(LX, LY);
				}
				else if (!FindVertex(GX, GY, NC[K], NI[K]))
				{
					NC[K] = nullptr;
					if (Chunk->Loose[I] > 1.f)
					{
						Grow.Add(FIntPoint(FloorDiv(GX, N), FloorDiv(GY, N)));
					}
					continue;
				}
				const float Hn = NC[K]->H0[NI[K]] - NC[K]->Cut[NI[K]] + NC[K]->Loose[NI[K]];
				const float Dist = K < 4 ? AAyTerrainChunk::Spacing : AAyTerrainChunk::Spacing * UE_SQRT_2;
				const float Excess = Hv - Hn - Tan * Dist;
				if (Excess > 0.3f)
				{
					Want[K] = Excess * (K < 4 ? 0.16f : 0.1f);
					Total += Want[K];
				}
			}
			if (Total <= 0.f)
			{
				continue;
			}
			const EAyGround Situ = Strata((EAyGroundClass)Chunk->Class[I], Chunk->Cut[I], Chunk->Noise[I]);
			const float Avail = Chunk->Loose[I] > 0.5f ? Chunk->Loose[I] + (Situ == EAyGround::Rock ? 0.f : Total) : Total;
			const float Scale = FMath::Min(1.f, Avail / Total);
			float LW[NG];
			LooseWeights(Chunk, I, LW);
			for (int32 K = 0; K < 8; ++K)
			{
				if (Want[K] <= 0.f || !NC[K])
				{
					continue;
				}
				const float M = Want[K] * Scale;
				const float FromLoose = FMath::Min(Chunk->Loose[I], M);
				const float FromSitu = M - FromLoose;
				float W[NG];
				for (int32 g = 0; g < NG; ++g) { W[g] = LW[g] * FromLoose; }
				if (FromSitu > 0.f)
				{
					const EAyGround G = Strata((EAyGroundClass)Chunk->Class[I], Chunk->Cut[I], Chunk->Noise[I]);
					W[(int32)G] += FromSitu;
					Chunk->Cut[I] += FromSitu;
				}
				Chunk->Loose[I] -= FromLoose;
				for (int32 g = 0; g < NG; ++g) { W[g] /= M; }
				AddLoose(NC[K], NI[K], M, W);
				if (NC[K] != Chunk)
				{
					NC[K]->bMeshDirty = true;
					NC[K]->bCollisionDirty = true;
					NC[K]->LastEditTime = FMath::Max(NC[K]->LastEditTime, Chunk->LastEditTime);
					Settling.Add(NC[K]->Coord);
				}
				OutMoved += M;
			}
		}
	}
	if (OutMoved > 0.f)
	{
		Chunk->bMeshDirty = true;
		Chunk->bCollisionDirty = true;
	}
	for (const FIntPoint& G : Grow)
	{
		if (AAyTerrainChunk* New = EnsureChunk(G))
		{
			Settling.Add(New->Coord);
		}
	}
}

void UAyTerrainSubsystem::FlowWater(AAyTerrainChunk* Chunk, float Dt, float& OutChanged)
{
	constexpr int32 N = AAyTerrainChunk::Cells;
	static const int32 DXs[4] = { 1, -1, 0, 0 };
	static const int32 DYs[4] = { 0, 0, 1, -1 };
	const int32 GX0 = Chunk->Coord.X * N, GY0 = Chunk->Coord.Y * N;
	bool bAny = false;
	for (int32 Y = 0; Y < N; ++Y)
	{
		for (int32 X = 0; X < N; ++X)
		{
			const int32 I = AAyTerrainChunk::Index(X, Y);
			const float H = Chunk->H0[I] - Chunk->Cut[I] + Chunk->Loose[I];
			float& W = Chunk->Water[I];
			if (Chunk->WaterTable > H + 0.5f && W < Chunk->WaterTable - H)
			{
				const float Add = FMath::Min(Chunk->WaterTable - H - W, 3.f * Dt);
				W += Add;
				OutChanged += Add;
			}
			if (W <= 0.01f)
			{
				W = 0.f;
				Chunk->Wet[I] = FMath::Max(0.f, Chunk->Wet[I] - Dt / 400.f);
				continue;
			}
			bAny = true;
			const float L = H + W;
			AAyTerrainChunk* NC[4];
			int32 NI[4];
			float F[4];
			float Total = 0.f;
			for (int32 K = 0; K < 4; ++K)
			{
				F[K] = 0.f;
				float Ln;
				const int32 LX = X + DXs[K], LY = Y + DYs[K];
				bool bFound = LX >= 0 && LY >= 0 && LX < N && LY < N;
				if (bFound)
				{
					NC[K] = Chunk;
					NI[K] = AAyTerrainChunk::Index(LX, LY);
				}
				else
				{
					bFound = FindVertex(GX0 + X + DXs[K], GY0 + Y + DYs[K], NC[K], NI[K]);
				}
				if (bFound)
				{
					Ln = NC[K]->H0[NI[K]] - NC[K]->Cut[NI[K]] + NC[K]->Loose[NI[K]] + NC[K]->Water[NI[K]];
				}
				else
				{
					NC[K] = nullptr;
					Ln = Chunk->H0[I];
				}
				if (L > Ln)
				{
					F[K] = (L - Ln) * 0.22f;
					Total += F[K];
				}
			}
			if (Total > 0.f)
			{
				const float Scale = FMath::Min(1.f, W * 0.9f / Total);
				for (int32 K = 0; K < 4; ++K)
				{
					if (F[K] <= 0.f) { continue; }
					const float M = F[K] * Scale;
					W -= M;
					if (NC[K])
					{
						NC[K]->Water[NI[K]] += M;
						if (NC[K] != Chunk)
						{
							NC[K]->bHasWater = true;
							NC[K]->bMeshDirty = true;
							if (Chunk->LastEditTime > NC[K]->LastEditTime) { NC[K]->LastEditTime = Chunk->LastEditTime; Watery.Add(NC[K]->Coord); }
						}
					}
					OutChanged += M;
				}
			}
			float Wt[NG], Wet, Humus;
			bool bActive;
			VertexSurface(GX0 + X, GY0 + Y, Wt, Wet, Humus, bActive);
			float Soak = 0.f;
			for (int32 g = 0; g < NG; ++g) { Soak += Wt[g] * SoakRate[g]; }
			if (Chunk->Cut[I] > 5.f) { Soak *= 0.04f; }
			if (Chunk->WaterTable > H) { Soak = 0.f; }
			const float S = FMath::Min(W, Soak * Dt);
			W -= S;
			Chunk->Wet[I] = FMath::Min(1.f, Chunk->Wet[I] + S * 0.4f + (W > 0.3f ? Dt * 0.2f : 0.f));
			OutChanged += S;
		}
	}
	Chunk->bHasWater = bAny;
	if (OutChanged > 0.05f)
	{
		Chunk->bMeshDirty = true;
		Chunk->bWaterDirty = true;
	}
}

void UAyTerrainSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	UpdatePlayerCollision();

	SimAccum = FMath::Min(SimAccum + DeltaTime, SimStep * 2.f);
	while (SimAccum >= SimStep)
	{
		SimAccum -= SimStep;
		const float SimNow = World->GetTimeSeconds();
		TArray<FIntPoint> Coords = Settling.Array();
		for (const FIntPoint& Coord : Coords)
		{
			AAyTerrainChunk* C = FindChunk(Coord);
			float Moved = 0.f;
			if (C)
			{
				Settle(C, Moved);
			}
			int32& Quiet = QuietCount.FindOrAdd(Coord);
			Quiet = Moved < 1.5f ? Quiet + 1 : 0;
			if (!C || Quiet > 8 || SimNow - C->LastEditTime > 12.f)
			{
				Settling.Remove(Coord);
				QuietCount.Remove(Coord);
			}
		}
		TArray<FIntPoint> Wet = Watery.Array();
		for (const FIntPoint& Coord : Wet)
		{
			AAyTerrainChunk* C = FindChunk(Coord);
			float Changed = 0.f;
			if (C)
			{
				FlowWater(C, SimStep, Changed);
			}
			if (!C || (!C->bHasWater && Changed < 0.01f) || SimNow - C->LastEditTime > 20.f)
			{
				Watery.Remove(Coord);
				if (C) { C->bMeshDirty = true; C->bWaterDirty = true; }
			}
		}
	}

	const double Start = FPlatformTime::Seconds();
	const float Now = World->GetTimeSeconds();
	static int32 Rebuilds = 0;
	static float LastStat = 0.f;
	if (Now - LastStat > 5.f && (Settling.Num() > 0 || Watery.Num() > 0 || Rebuilds > 0))
	{
		UE_LOG(LogAyWorld, Log, TEXT("Terrain : %d tronçons, éboulement %d, eau %d, reconstructions %d en 5 s"), Chunks.Num(), Settling.Num(), Watery.Num(), Rebuilds);
		LastStat = Now;
		Rebuilds = 0;
	}
	for (auto& Pair : Chunks)
	{
		AAyTerrainChunk* C = Pair.Value;
		if (!C || !C->bMeshDirty || Now - C->LastVisualUpdate < 0.1f)
		{
			continue;
		}
		C->LastVisualUpdate = Now;
		++Rebuilds;
		C->RebuildMeshes(C->bCollisionDirty && Now - C->LastCollisionUpdate > 0.3f);
		if (Now - LastFoliageSweep > 0.25f)
		{
			LastFoliageSweep = Now;
			HideFoliage(C->Origin() + FVector2D(AAyTerrainChunk::Size * 0.5f), AAyTerrainChunk::Size * 0.75f);
		}
		if (C->bCollisionDirty)
		{
			PendingCollision.Add(Pair.Key);
		}
		UpdateMask(C);
		if (FPlatformTime::Seconds() - Start > 0.004)
		{
			break;
		}
	}
	for (auto It = PendingCollision.CreateIterator(); It; ++It)
	{
		AAyTerrainChunk* C = FindChunk(*It);
		if (!C || !C->bCollisionDirty)
		{
			It.RemoveCurrent();
		}
		else if (Now - C->LastCollisionUpdate > 0.3f && !C->bMeshDirty)
		{
			C->RebuildMeshes(true);
			It.RemoveCurrent();
		}
	}

	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0))
	{
		FVector2D P(Pawn->GetActorLocation());
		if (World->GetTimeSeconds() < MaskFocusUntil && FVector2D::Distance(P, MaskFocus) < 45000.f)
		{
			P = (P + MaskFocus) * 0.5f;
		}
		const FVector2D Center = FVector2D(MaskOriginTexel.X + MaskSize / 2, MaskOriginTexel.Y + MaskSize / 2) * MaskTexel;
		if (FVector2D::Distance(P, Center) > 15000.f)
		{
			RecenterMask(P);
		}
	}
	UploadMask();
}

void UAyTerrainSubsystem::UpdatePlayerCollision()
{
	ACharacter* Char = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	UCapsuleComponent* Capsule = Char ? Char->GetCapsuleComponent() : nullptr;
	if (!Capsule)
	{
		return;
	}
	TSet<TWeakObjectPtr<UPrimitiveComponent>> Want;
	const FVector2D P(Char->GetActorLocation());
	const float M = Capsule->GetScaledCapsuleRadius() + 15.f;
	const FVector2D Corners[4] = { P + FVector2D(-M, -M), P + FVector2D(M, -M), P + FVector2D(-M, M), P + FVector2D(M, M) };
	bool bInside = true;
	for (const FVector2D& Q : Corners)
	{
		bInside &= IsCovered(Q);
	}
	if (bInside)
	{
		for (const FVector2D& Q : Corners)
		{
			if (const AAyTerrainChunk* C = FindChunk(FIntPoint(FMath::FloorToInt(Q.X / AAyTerrainChunk::Size), FMath::FloorToInt(Q.Y / AAyTerrainChunk::Size))))
			{
				for (const TWeakObjectPtr<UPrimitiveComponent>& L : C->LandscapeCollision)
				{
					Want.Add(L);
				}
			}
		}
	}
	for (const TWeakObjectPtr<UPrimitiveComponent>& L : IgnoredLandscape)
	{
		if (!Want.Contains(L) && L.IsValid())
		{
			Capsule->IgnoreComponentWhenMoving(L.Get(), false);
		}
	}
	for (const TWeakObjectPtr<UPrimitiveComponent>& L : Want)
	{
		if (!IgnoredLandscape.Contains(L) && L.IsValid())
		{
			Capsule->IgnoreComponentWhenMoving(L.Get(), true);
		}
	}
	IgnoredLandscape = MoveTemp(Want);
}

void UAyTerrainSubsystem::RefreshFoliageComponents()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	if (Now - FoliageRefreshTime > 20.f)
	{
		FoliageRefreshTime = Now;
		FoliageComponents.Reset();
		for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
		{
			UInstancedStaticMeshComponent* C = *It;
			if (C->GetWorld() != World || !C->IsRegistered() || C->GetInstanceCount() == 0 || !C->GetStaticMesh())
			{
				continue;
			}
			const AActor* Owner = C->GetOwner();
			if (Owner && (Owner->IsA<AAyResourceField>() || Owner->IsA<AAyDebrisBurst>() || Owner->IsA<AAyTerrainChunk>()
				|| Owner->GetClass()->GetName().Contains(TEXT("Build"))))
			{
				continue;
			}
			const FBoxSphereBounds B = C->GetStaticMesh()->GetBounds();
			if (B.BoxExtent.Z * 2.f < 170.f && B.SphereRadius < 160.f)
			{
				FoliageComponents.Add(C);
			}
		}
	}
}

void UAyTerrainSubsystem::HideFoliageInBox(const FBox& Box)
{
	RefreshFoliageComponents();
	const FVector C = Box.GetCenter();
	const float R = Box.GetExtent().Size2D();
	for (UInstancedStaticMeshComponent* Comp : FoliageComponents)
	{
		if (!Comp || !Comp->IsRegistered() || !Comp->Bounds.GetBox().IntersectXY(Box))
		{
			continue;
		}
		bool bChanged = false;
		for (const int32 Idx : Comp->GetInstancesOverlappingSphere(C, R + 60.f, true))
		{
			FTransform T;
			if (!Comp->GetInstanceTransform(Idx, T, true) || T.GetScale3D().IsNearlyZero())
			{
				continue;
			}
			const FVector L = T.GetLocation();
			if (L.X >= Box.Min.X && L.X <= Box.Max.X && L.Y >= Box.Min.Y && L.Y <= Box.Max.Y && L.Z <= Box.Max.Z + 5.f)
			{
				T.SetScale3D(FVector(0.001f));
				Comp->UpdateInstanceTransform(Idx, T, true, false, true);
				bChanged = true;
			}
		}
		if (bChanged)
		{
			Comp->MarkRenderStateDirty();
		}
	}
}

void UAyTerrainSubsystem::HideFoliage(const FVector2D& Center, float Radius)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	RefreshFoliageComponents();
	float GroundZ = 0.f;
	SampleLandscape(Center, GroundZ);
	const FVector C3(Center.X, Center.Y, GroundZ);
	for (UInstancedStaticMeshComponent* C : FoliageComponents)
	{
		if (!C || !C->IsRegistered())
		{
			continue;
		}
		const FBox B = C->Bounds.GetBox();
		if (Center.X + Radius < B.Min.X || Center.X - Radius > B.Max.X || Center.Y + Radius < B.Min.Y || Center.Y - Radius > B.Max.Y)
		{
			continue;
		}
		const TArray<int32> Hits = C->GetInstancesOverlappingSphere(C3, Radius + 60.f, true);
		bool bChanged = false;
		for (const int32 Idx : Hits)
		{
			FTransform T;
			if (!C->GetInstanceTransform(Idx, T, true) || T.GetScale3D().IsNearlyZero())
			{
				continue;
			}
			const FVector L = T.GetLocation();
			if (FVector2D::Distance(FVector2D(L), Center) > Radius + 40.f) { continue; }
			bool bDisturbed = false;
			for (int32 K = 0; K < 5 && !bDisturbed; ++K)
			{
				const FVector2D Q = FVector2D(L) + (K == 0 ? FVector2D::ZeroVector : FVector2D(K == 1 ? 25.f : K == 2 ? -25.f : 0.f, K == 3 ? 25.f : K == 4 ? -25.f : 0.f));
				AAyTerrainChunk* Ch;
				int32 I;
				bDisturbed = FindVertex(ToG(Q.X), ToG(Q.Y), Ch, I) && (Ch->Cut[I] > 3.f || Ch->Loose[I] > 4.f || Ch->Water[I] > 3.f);
			}
			if (bDisturbed)
			{
				T.SetScale3D(FVector(0.001f));
				C->UpdateInstanceTransform(Idx, T, true, false, true);
				bChanged = true;
			}
		}
		if (bChanged)
		{
			C->MarkRenderStateDirty();
		}
	}
}

void UAyTerrainSubsystem::UseClassicLandscape(const FVector2D& Center, float Radius)
{
	static FBoolProperty* NaniteActive = FindFProperty<FBoolProperty>(ULandscapeComponent::StaticClass(), TEXT("bNaniteActive"));
	for (ALandscapeProxy* L : Landscapes)
	{
		if (!L || ClassicProxies.Contains(L))
		{
			continue;
		}
		const FBox B = L->GetComponentsBoundingBox(false, true);
		if (Center.X + Radius < B.Min.X || Center.X - Radius > B.Max.X || Center.Y + Radius < B.Min.Y || Center.Y - Radius > B.Max.Y)
		{
			continue;
		}
		TInlineComponentArray<ULandscapeComponent*> Comps(L);
		for (ULandscapeComponent* C : Comps)
		{
			if (NaniteActive) { NaniteActive->SetPropertyValue_InContainer(C, false); }
			if (CVarAyClassicShadows.GetValueOnGameThread() == 0) { C->SetCastShadow(false); }
			C->MarkRenderStateDirty();
		}
		TInlineComponentArray<ULandscapeNaniteComponent*> Nanite(L);
		for (ULandscapeNaniteComponent* N : Nanite)
		{
			N->SetVisibility(false);
		}
		ClassicProxies.Add(L);
		UE_LOG(LogAyWorld, Log, TEXT("Terrain modifiable : tuile %s en rendu classique (%d composants)"), *L->GetName(), Comps.Num());
	}
}

void UAyTerrainSubsystem::UpdateMask(AAyTerrainChunk* Chunk)
{
	if (MaskData.Num() != MaskSize * MaskSize)
	{
		return;
	}
	constexpr int32 N = AAyTerrainChunk::Cells;
	const int32 TX0 = Chunk->Coord.X * N / 2 - MaskOriginTexel.X, TY0 = Chunk->Coord.Y * N / 2 - MaskOriginTexel.Y;
	if (TX0 + N / 2 <= 1 || TY0 + N / 2 <= 1 || TX0 >= MaskSize - 1 || TY0 >= MaskSize - 1)
	{
		return;
	}
	for (int32 TY = 0; TY < N / 2; ++TY)
	{
		for (int32 TX = 0; TX < N / 2; ++TX)
		{
			const int32 MX = TX0 + TX, MY = TY0 + TY;
			if (MX < 1 || MY < 1 || MX >= MaskSize - 1 || MY >= MaskSize - 1)
			{
				continue;
			}
			float V = 0.f;
			for (int32 K = 0; K < 4; ++K)
			{
				const int32 I = AAyTerrainChunk::Index(TX * 2 + (K & 1), TY * 2 + (K >> 1));
				V = FMath::Max(V, FMath::SmoothStep(2.f, 7.f, Chunk->Cut[I] - Chunk->Loose[I]));
			}
			MaskData[MY * MaskSize + MX] = (uint8)FMath::RoundToInt(V * 255.f);
		}
	}
	const FIntRect R(FMath::Max(TX0, 0), FMath::Max(TY0, 0), FMath::Min(TX0 + N / 2, MaskSize), FMath::Min(TY0 + N / 2, MaskSize));
	if (bMaskDirty) { MaskDirty.Union(R); } else { MaskDirty = R; bMaskDirty = true; }
}

void UAyTerrainSubsystem::RecenterMask(const FVector2D& Center)
{
	const int32 CX = FMath::RoundToInt(Center.X / MaskTexel / 64.f) * 64, CY = FMath::RoundToInt(Center.Y / MaskTexel / 64.f) * 64;
	MaskOriginTexel = FIntPoint(CX - MaskSize / 2, CY - MaskSize / 2);
	FMemory::Memzero(MaskData.GetData(), MaskData.Num());
	for (auto& Pair : Chunks)
	{
		if (Pair.Value) { UpdateMask(Pair.Value); }
	}
	MaskDirty = FIntRect(0, 0, MaskSize, MaskSize);
	bMaskDirty = true;
	if (TerrainMPC)
	{
		UKismetMaterialLibrary::SetVectorParameterValue(this, TerrainMPC, TEXT("DigMaskOrigin"),
			FLinearColor(CX * MaskTexel, CY * MaskTexel, MaskSize * MaskTexel, 0.f));
	}
}

void UAyTerrainSubsystem::UploadMask()
{
	if (!bMaskDirty || !MaskTexture || !MaskTexture->GetResource())
	{
		return;
	}
	bMaskDirty = false;
	const FIntRect R = MaskDirty;
	const int32 W = R.Width(), H = R.Height();
	if (W <= 0 || H <= 0)
	{
		return;
	}
	uint8* Buffer = new uint8[W * H];
	for (int32 Y = 0; Y < H; ++Y)
	{
		FMemory::Memcpy(Buffer + Y * W, MaskData.GetData() + (R.Min.Y + Y) * MaskSize + R.Min.X, W);
	}
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(R.Min.X, R.Min.Y, 0, 0, W, H);
	MaskTexture->UpdateTextureRegions(0, 1, Region, W, 1, Buffer, [](uint8* Data, const FUpdateTextureRegion2D* Regions)
	{
		delete[] Data;
		delete Regions;
	});
}
