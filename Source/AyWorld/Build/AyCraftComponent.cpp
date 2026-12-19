#include "Build/AyCraftComponent.h"
#include "Build/AyTerrainSubsystem.h"
#include "Build/AyCraftSave.h"
#include "TimerManager.h"
#include "AyWorldCharacter.h"
#include "AyWorld.h"
#include "Inventory/AyInventoryComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/UObjectIterator.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"

#define LOCTEXT_NAMESPACE "AyCraft"

namespace AyCraftCompLocal
{
	const FName ToolItems[] = { AyItems::Pickaxe, AyItems::Shovel, AyItems::Rake, AyItems::Bucket, AyItems::BucketWater,
		AyItems::Saw, AyItems::Chisel, AyItems::Hammer };
	const float TiltAngles[] = { 0.f, 90.f, 30.f, 45.f, 60.f, 15.f };

	FText GroundName(EAyGround G)
	{
		switch (G)
		{
		case EAyGround::Sand:   return LOCTEXT("GSand", "sable");
		case EAyGround::Gravel: return LOCTEXT("GGravel", "gravier");
		case EAyGround::Clay:   return LOCTEXT("GClay", "argile");
		case EAyGround::Snow:   return LOCTEXT("GSnow", "neige");
		case EAyGround::Rock:   return LOCTEXT("GRock", "roche");
		default:                return LOCTEXT("GSoil", "terre");
		}
	}

	FVector RotatedHalf(const FQuat& Rel, const FVector& Half)
	{
		const FVector AX = Rel.RotateVector(FVector::ForwardVector), AY = Rel.RotateVector(FVector::RightVector), AZ = Rel.RotateVector(FVector::UpVector);
		return FVector(
			FMath::Abs(AX.X) * Half.X + FMath::Abs(AY.X) * Half.Y + FMath::Abs(AZ.X) * Half.Z,
			FMath::Abs(AX.Y) * Half.X + FMath::Abs(AY.Y) * Half.Y + FMath::Abs(AZ.Y) * Half.Z,
			FMath::Abs(AX.Z) * Half.X + FMath::Abs(AY.Z) * Half.Y + FMath::Abs(AZ.Z) * Half.Z);
	}
}
using namespace AyCraftCompLocal;

UAyCraftComponent::UAyCraftComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UAyCraftComponent::BeginPlay()
{
	Super::BeginPlay();
	FTimerHandle H;
	GetWorld()->GetTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]() { LoadCraft(); }), 0.5f, false);
}

void UAyCraftComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bLoaded && AutosaveInterval > 0.f)
	{
		SaveCraft();
	}
	Super::EndPlay(Reason);
}

bool UAyCraftComponent::BuildHouseAt(const FVector& Center, float Yaw)
{
	AAyBuildManager* M = Manager();
	UAyTerrainSubsystem* T = Terrain();
	if (!M || !T || HouseQueueNext < HouseQueue.Num())
	{
		return false;
	}
	const int32 Brick = M->FindDef(AyItems::StoneBrick), PlankD = M->FindDef(AyItems::Plank), BeamD = M->FindDef(AyItems::Beam);
	const int32 ShingleD = M->FindDef(AyItems::Shingles), DoorD = M->FindDef(AyItems::Door);
	if (Brick == INDEX_NONE || PlankD == INDEX_NONE || BeamD == INDEX_NONE || ShingleD == INDEX_NONE || DoorD == INDEX_NONE)
	{
		return false;
	}
	const FQuat H = FQuat(FRotator(0.f, Yaw, 0.f)) * FQuat(FRotator(0.f, -90.f, 0.f));
	const FVector Origin = Center + FVector(0.f, 0.f, 2.f);
	HouseQueue.Reset();
	HouseQueueNext = 0;
	HouseQueueAccum = 0.f;
	auto Put = [&](int32 Def, const FVector& L, const FRotator& R)
	{
		HouseQueue.Add({ Def, FTransform(H * FQuat(R), Origin + H.RotateVector(L)) });
	};
	constexpr float HX = 250.f, HY = 200.f;
	float Lo = Center.Z;
	for (const FVector2D& Off : { FVector2D(-260, -210), FVector2D(260, -210), FVector2D(-260, 210), FVector2D(260, 210) })
	{
		const FVector W = H.RotateVector(FVector(Off.X, Off.Y, 0.f));
		float Z;
		if (T->GetSurfaceHeight(FVector2D(Center + W), Z) || T->GetLandscapeHeight(FVector2D(Center + W), Z))
		{
			Lo = FMath::Min(Lo, Z);
		}
	}
	const int32 FirstCourse = -2 - FMath::CeilToInt((Center.Z - Lo) / 25.f);
	for (int32 C = FirstCourse; C < 10; ++C)
	{
		const float Z = C * 25.f + 12.5f;
		const bool bEven = ((C % 2) + 2) % 2 == 0;
		const int32 NX = FMath::RoundToInt(2.f * HX / 50.f) - (bEven ? 0 : 1);
		const int32 NY = FMath::RoundToInt(2.f * HY / 50.f) - (bEven ? 1 : 0);
		for (int32 i = 0; i < NX; ++i)
		{
			const float X = (i - (NX - 1) * 0.5f) * 50.f;
			for (const float Y : { -(HY - 12.5f), HY - 12.5f })
			{
				if (Y < 0.f && C >= 0 && C <= 8 && FMath::Abs(X) - 25.f < 49.f)
				{
					continue;
				}
				Put(Brick, FVector(X, Y, Z), FRotator::ZeroRotator);
			}
		}
		for (int32 i = 0; i < NY; ++i)
		{
			const float Y = (i - (NY - 1) * 0.5f) * 50.f;
			for (const float X : { -(HX - 12.5f), HX - 12.5f })
			{
				Put(Brick, FVector(X, Y, Z), FRotator(0.f, 90.f, 0.f));
			}
		}
	}
	for (const float X : { -58.f, 58.f })
	{
		Put(BeamD, FVector(X, -(HY - 12.5f), 120.f), FRotator(90.f, 0.f, 0.f));
	}
	Put(DoorD, FVector(0.f, -(HY - 12.5f), 105.f), FRotator::ZeroRotator);
	for (float Y = -HY + 37.5f; Y <= HY - 37.5f + 1.f; Y += 25.f)
	{
		for (const float X : { -100.f, 100.f })
		{
			Put(PlankD, FVector(X, Y, 2.f), FRotator::ZeroRotator);
		}
	}
	const float Top = 250.f, Pitch = 30.f;
	const float CosP = FMath::Cos(FMath::DegreesToRadians(Pitch)), SinP = FMath::Sin(FMath::DegreesToRadians(Pitch));
	const float Ridge = Top + HY * SinP / CosP;
	for (const float X : { -120.f, 120.f })
	{
		Put(BeamD, FVector(X, 0.f, Ridge - 12.f), FRotator::ZeroRotator);
	}
	for (const float X : { -230.f, -115.f, 0.f, 115.f, 230.f })
	{
		for (const float Side : { -1.f, 1.f })
		{
			const float S = 130.f;
			Put(BeamD, FVector(X, Side * S * CosP, Ridge - S * SinP - 12.f), FRotator(-Pitch, Side * 90.f, 0.f));
		}
	}
	for (const float X : { -(HX - 12.5f), HX - 12.5f })
	{
		for (int32 C = 10; ; ++C)
		{
			const float Z = C * 25.f + 12.5f;
			const float HalfW = (Ridge - 14.f - (Z + 12.5f)) * CosP / SinP;
			const int32 N = FMath::FloorToInt(2.f * HalfW / 50.f);
			if (N < 1)
			{
				break;
			}
			for (int32 i = 0; i < N; ++i)
			{
				Put(Brick, FVector(X, (i - (N - 1) * 0.5f) * 50.f, Z), FRotator(0.f, 90.f, 0.f));
			}
		}
	}
	for (const float X : { -240.f, -120.f, 0.f, 120.f, 240.f })
	{
		for (const float Side : { -1.f, 1.f })
		{
			for (const float S : { 60.f, 180.f, 300.f })
			{
				Put(ShingleD, FVector(X, Side * S * CosP, Ridge - S * SinP + 3.f), FRotator(0.f, 0.f, Side * Pitch));
			}
		}
	}
	UE_LOG(LogAyWorld, Log, TEXT("Maison en kit : %d pièces à monter"), HouseQueue.Num());
	return true;
}

bool UAyCraftComponent::ComputeHouseSite(FVector& OutCenter, float& OutYaw, bool& bOutValid) const
{
	FVector Loc, Dir;
	Eye(Loc, Dir);
	const UAyTerrainSubsystem* T = Terrain();
	FHitResult Hit;
	if (!T || !T->TraceTerrain(Loc, Loc + Dir * 1400.f, Hit, GetOwner()))
	{
		return false;
	}
	OutYaw = FMath::RoundToFloat(Dir.Rotation().Yaw / 90.f) * 90.f + UserYaw;
	const FQuat H = FQuat(FRotator(0.f, OutYaw, 0.f)) * FQuat(FRotator(0.f, -90.f, 0.f));
	FVector2D C(Hit.ImpactPoint);
	const FVector2D P(GetOwner()->GetActorLocation());
	if (FVector2D::Distance(C, P) < 400.f)
	{
		C = P + (C - P).GetSafeNormal() * 400.f;
	}
	float Lo = UE_BIG_NUMBER, Hi = -UE_BIG_NUMBER;
	for (const FVector2D& Off : { FVector2D(-260, -210), FVector2D(260, -210), FVector2D(-260, 210), FVector2D(260, 210), FVector2D(0, 0) })
	{
		const FVector W = H.RotateVector(FVector(Off.X, Off.Y, 0.f));
		float Z;
		if (T->GetSurfaceHeight(C + FVector2D(W), Z) || T->GetLandscapeHeight(C + FVector2D(W), Z))
		{
			Lo = FMath::Min(Lo, Z);
			Hi = FMath::Max(Hi, Z);
		}
	}
	if (Hi < -1e6f)
	{
		return false;
	}
	OutCenter = FVector(C.X, C.Y, Hi);
	bOutValid = Hi - Lo < 250.f && HouseQueueNext >= HouseQueue.Num();
	return true;
}

void UAyCraftComponent::UpdateHouseGhost()
{
	if (Kind != EKind::House)
	{
		if (HouseGhost && HouseGhost->IsVisible()) { HouseGhost->SetVisibility(false); }
		return;
	}
	if (!HouseGhost)
	{
		HouseGhost = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("HouseGhost"));
		HouseGhost->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		HouseGhost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HouseGhost->SetCastShadow(false);
		HouseGhost->SetMobility(EComponentMobility::Movable);
		HouseGhost->SetUsingAbsoluteLocation(true);
		HouseGhost->SetUsingAbsoluteRotation(true);
		HouseGhost->SetUsingAbsoluteScale(true);
		HouseGhost->SetupAttachment(GetOwner()->GetRootComponent());
		HouseGhost->RegisterComponent();
		if (GhostMaterial)
		{
			if (!GhostMID) { GhostMID = UMaterialInstanceDynamic::Create(GhostMaterial, this); }
			HouseGhost->SetMaterial(0, GhostMID);
		}
	}
	float Yaw;
	bool bValid;
	if (!ComputeHouseSite(HouseCenter, Yaw, bValid))
	{
		HouseGhost->SetVisibility(false);
		bHouseSiteValid = false;
		return;
	}
	HouseYaw = Yaw;
	bHouseSiteValid = bValid;
	const FQuat H = FQuat(FRotator(0.f, Yaw, 0.f)) * FQuat(FRotator(0.f, -90.f, 0.f));
	HouseGhost->SetWorldTransform(FTransform(H, HouseCenter + FVector(0.f, 0.f, 215.f), FVector(5.0f, 4.0f, 4.3f)));
	HouseGhost->SetVisibility(true);
	if (GhostMID)
	{
		GhostMID->SetVectorParameterValue(TEXT("Color"), bValid ? FLinearColor(0.75f, 0.95f, 1.f, 0.22f) : FLinearColor(1.f, 0.25f, 0.15f, 0.25f));
	}
}

void UAyCraftComponent::TickHouseQueue(float DeltaTime)
{
	if (HouseQueueNext >= HouseQueue.Num())
	{
		return;
	}
	AAyBuildManager* M = Manager();
	if (!M)
	{
		HouseQueue.Reset();
		HouseQueueNext = 0;
		return;
	}
	HouseQueueAccum += DeltaTime * HouseBuildRate;
	while (HouseQueueAccum >= 1.f && HouseQueueNext < HouseQueue.Num())
	{
		HouseQueueAccum -= 1.f;
		const FQueuedPiece& Q = HouseQueue[HouseQueueNext++];
		M->AddPiece(Q.Def, Q.Transform);
		if (HouseQueueNext % 6 == 0)
		{
			if (USoundBase* S = M->GetDefs()[Q.Def].PlaceSound)
			{
				UGameplayStatics::PlaySoundAtLocation(this, S, Q.Transform.GetLocation(), 0.55f, FMath::FRandRange(0.9f, 1.1f));
			}
		}
	}
	if (HouseQueueNext >= HouseQueue.Num())
	{
		UE_LOG(LogAyWorld, Log, TEXT("Maison en kit montée (%d pièces)"), HouseQueue.Num());
		if (AAyWorldCharacter* Char = GetCharacter())
		{
			Char->ShowNotice(LOCTEXT("HouseDone", "La maison est montée"), 3.f);
		}
		HouseQueue.Reset();
		HouseQueueNext = 0;
	}
}

bool UAyCraftComponent::SaveCraft()
{
	AAyWorldCharacter* Char = GetCharacter();
	UAyTerrainSubsystem* T = Terrain();
	if (!Char || !T)
	{
		return false;
	}
	UAyCraftSaveGame* Save = Cast<UAyCraftSaveGame>(UGameplayStatics::CreateSaveGameObject(UAyCraftSaveGame::StaticClass()));
	T->ExportChunks(Save->Chunks);
	if (AAyBuildManager* M = ManagerRef.Get())
	{
		for (const FAyPlacedPiece& P : M->GetPieces())
		{
			if (P.IsValid())
			{
				Save->Pieces.Add({ M->GetDefs()[P.Def].Item, P.Transform });
			}
		}
		SavedPieceCounter = M->GetChangeCounter();
	}
	if (const UAyInventoryComponent* Inv = Char->GetInventoryComponent())
	{
		Save->Slots = Inv->GetSlots();
		Save->ActiveSlot = Inv->GetActiveSlot();
		SavedInventoryTime = Inv->GetLastChangeTime();
	}
	SavedTerrainCounter = T->GetChangeCounter();
	const bool bOk = UGameplayStatics::SaveGameToSlot(Save, UAyCraftSaveGame::SlotName, 0);
	UE_LOG(LogAyWorld, Log, TEXT("Artisanat sauvegardé : %d tronçons, %d pièces (%s)"), Save->Chunks.Num(), Save->Pieces.Num(), bOk ? TEXT("ok") : TEXT("échec"));
	return bOk;
}

bool UAyCraftComponent::LoadCraft()
{
	bLoaded = true;
	AAyWorldCharacter* Char = GetCharacter();
	UAyTerrainSubsystem* T = Terrain();
	if (!Char || !T || !UGameplayStatics::DoesSaveGameExist(UAyCraftSaveGame::SlotName, 0))
	{
		return false;
	}
	const UAyCraftSaveGame* Save = Cast<UAyCraftSaveGame>(UGameplayStatics::LoadGameFromSlot(UAyCraftSaveGame::SlotName, 0));
	if (!Save)
	{
		return false;
	}
	for (const FAyChunkSave& C : Save->Chunks)
	{
		T->ImportChunk(C);
	}
	AAyBuildManager* M = Manager();
	int32 Placed = 0;
	for (const FAyPieceSave& P : Save->Pieces)
	{
		const int32 Def = M ? M->FindDef(P.Item) : INDEX_NONE;
		if (Def != INDEX_NONE && M->AddPiece(Def, P.Transform) != INDEX_NONE)
		{
			++Placed;
		}
	}
	if (UAyInventoryComponent* Inv = Char->GetInventoryComponent(); Inv && Save->Slots.Num() > 0)
	{
		Inv->SetSlots(Save->Slots, Save->ActiveSlot);
		if (Inv->CountItem(AyItems::Manual) == 0) { Inv->AddItem(AyItems::Manual, 1); }
	}
	SavedTerrainCounter = T->GetChangeCounter();
	SavedPieceCounter = M ? M->GetChangeCounter() : -1;
	SavedInventoryTime = Char->GetInventoryComponent() ? Char->GetInventoryComponent()->GetLastChangeTime() : -1.f;
	UE_LOG(LogAyWorld, Log, TEXT("Artisanat chargé : %d tronçons, %d pièces"), Save->Chunks.Num(), Placed);
	return true;
}

AAyWorldCharacter* UAyCraftComponent::GetCharacter() const
{
	return Cast<AAyWorldCharacter>(GetOwner());
}

UAyTerrainSubsystem* UAyCraftComponent::Terrain() const
{
	return UAyTerrainSubsystem::Get(this);
}

AAyBuildManager* UAyCraftComponent::Manager()
{
	if (!ManagerRef.IsValid())
	{
		ManagerRef = AAyBuildManager::Get(GetWorld(), Pieces);
	}
	return ManagerRef.Get();
}

void UAyCraftComponent::Eye(FVector& OutLoc, FVector& OutDir) const
{
	FRotator Rot;
	GetOwner()->GetActorEyesViewPoint(OutLoc, Rot);
	OutDir = Rot.Vector();
}

bool UAyCraftComponent::HandlesItem(FName Item) const
{
	if (Item.IsNone())
	{
		return false;
	}
	for (const FName& T : ToolItems)
	{
		if (T == Item) { return true; }
	}
	EAyGround G;
	return Item == AyItems::HouseKit || AyItems::ToGround(Item, G) || Pieces.ContainsByPredicate([Item](const FAyPieceDef& D) { return D.Item == Item; });
}

bool UAyCraftComponent::IsBusy() const
{
	return View.IsValid() && View->IsSwinging();
}

void UAyCraftComponent::SetActiveItem(FName Item, UAyAxeComponent* ToolView)
{
	EAyGround G;
	EKind NewKind = EKind::None;
	if (HandlesItem(Item))
	{
		NewKind = Item == AyItems::HouseKit ? EKind::House : AyItems::ToGround(Item, G) ? EKind::Loose
			: Pieces.ContainsByPredicate([Item](const FAyPieceDef& D) { return D.Item == Item; }) ? EKind::Piece : EKind::Tool;
	}
	if (ToolView && !View.IsValid())
	{
		View = ToolView;
		ToolView->OnImpact.AddUObject(this, &UAyCraftComponent::HandleImpact);
	}
	const bool bChanged = Item != Active;
	Active = NewKind == EKind::None ? NAME_None : Item;
	Kind = NewKind;
	WorkPiece = INDEX_NONE;
	WorkStrokes = 0;

	UAyAxeComponent* V = View.Get();
	const FName VisualItem = Kind == EKind::Loose ? AyItems::Shovel : (Item == AyItems::BucketWater ? AyItems::Bucket : Item);
	const FAyToolVisual* Vis = Kind == EKind::Loose || Kind == EKind::Tool
		? Tools.FindByPredicate([VisualItem](const FAyToolVisual& T) { return T.Item == VisualItem; }) : nullptr;
	if (V)
	{
		if (V->IsEquipped() && (bChanged || !Vis))
		{
			V->Unequip();
		}
		if (Vis && Vis->Mesh && !V->IsEquipped())
		{
			V->ViewModelMesh = Vis->Mesh;
			V->MeshOffset = Vis->MeshOffset;
			V->HoldLocation = Vis->HoldLocation;
			V->HoldRotation = Vis->HoldRotation;
			if (Vis->SwingKeys.Num() >= 2)
			{
				V->SwingKeys = Vis->SwingKeys;
				V->RecoilKeys = Vis->RecoilKeys;
			}
			else
			{
				V->SwingKeys = GetDefault<UAyAxeComponent>()->SwingKeys;
				V->RecoilKeys = GetDefault<UAyAxeComponent>()->RecoilKeys;
			}
			V->ImpactTime = Vis->ImpactTime;
			V->SwingSound = Vis->SwingSound;
			V->bAimForearmAtElbow = Vis->bAimForearmAtElbow;
			V->GripForearmDir = Vis->GripForearmDir;
			V->GripHandleDir = Vis->GripHandleDir;
			V->Equip();
		}
	}

	if (Kind == EKind::Piece)
	{
		if (!Ghost)
		{
			Ghost = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("BuildGhost"));
			Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Ghost->SetCastShadow(false);
			Ghost->SetMobility(EComponentMobility::Movable);
			Ghost->SetUsingAbsoluteLocation(true);
			Ghost->SetUsingAbsoluteRotation(true);
			Ghost->SetUsingAbsoluteScale(true);
			Ghost->SetupAttachment(GetOwner()->GetRootComponent());
			Ghost->RegisterComponent();
			if (GhostMaterial)
			{
				GhostMID = UMaterialInstanceDynamic::Create(GhostMaterial, this);
			}
		}
		GhostDef = Manager() ? Manager()->FindDef(Item) : INDEX_NONE;
		if (bChanged)
		{
			UserYaw = 0.f;
			TiltStep = 0;
		}
		if (GhostDef != INDEX_NONE)
		{
			Ghost->SetStaticMesh(Manager()->GetDefs()[GhostDef].Mesh);
			if (GhostMID)
			{
				for (int32 i = 0; i < Ghost->GetNumMaterials(); ++i) { Ghost->SetMaterial(i, GhostMID); }
			}
		}
		Ghost->SetVisibility(false);
	}
	else if (Ghost)
	{
		Ghost->SetVisibility(false);
	}
}

void UAyCraftComponent::Primary()
{
	LastPrimaryTime = GetWorld()->GetTimeSeconds();
	if (Kind == EKind::House)
	{
		AAyWorldCharacter* Char = GetCharacter();
		UAyInventoryComponent* Inv = Char ? Char->GetInventoryComponent() : nullptr;
		UE_LOG(LogAyWorld, Log, TEXT("Maison en kit : clic (emprise %s, kits %d)"), bHouseSiteValid ? TEXT("valide") : TEXT("refusée"), Inv ? Inv->CountItem(AyItems::HouseKit) : -1);
		if (bHouseSiteValid && Inv && Inv->CountItem(AyItems::HouseKit) > 0 && BuildHouseAt(HouseCenter, HouseYaw))
		{
			Inv->RemoveItem(AyItems::HouseKit, 1);
			bHouseSiteValid = false;
		}
		return;
	}
	if (Kind == EKind::Piece)
	{
		PlacePiece();
		return;
	}
	if (Kind != EKind::Tool && Kind != EKind::Loose)
	{
		return;
	}
	UAyAxeComponent* V = View.Get();
	if (V && V->IsEquipped())
	{
		V->StartSwing();
	}
	else if (GetWorld()->GetTimeSeconds() - LastPlaceTime > 0.25f)
	{
		LastPlaceTime = GetWorld()->GetTimeSeconds();
		HandleImpact();
	}
}

void UAyCraftComponent::RotatePiece()
{
	if (Kind == EKind::Piece || Kind == EKind::House)
	{
		UserYaw = FMath::Fmod(UserYaw + 90.f, 360.f);
	}
}

void UAyCraftComponent::TiltPiece()
{
	if (Kind == EKind::Piece && Manager() && Manager()->GetDefs().IsValidIndex(GhostDef) && Manager()->GetDefs()[GhostDef].bCanTilt)
	{
		TiltStep = (TiltStep + 1) % UE_ARRAY_COUNT(TiltAngles);
	}
}

bool UAyCraftComponent::TraceView(float Dist, FHitResult& OutHit, bool& bTerrain) const
{
	FVector Loc, Dir;
	Eye(Loc, Dir);
	bTerrain = false;
	if (const UAyTerrainSubsystem* T = Terrain())
	{
		bTerrain = T->TraceTerrain(Loc, Loc + Dir * Dist, OutHit, GetOwner());
		return OutHit.bBlockingHit;
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(AyCraftTrace), false, GetOwner());
	return GetWorld()->LineTraceSingleByChannel(OutHit, Loc, Loc + Dir * Dist, ECC_Visibility, Q);
}

int32 UAyCraftComponent::TargetPiece(FHitResult* OutHit) const
{
	FHitResult Hit;
	bool bTerrain;
	if (!ManagerRef.IsValid() || !TraceView(Reach + 80.f, Hit, bTerrain))
	{
		return INDEX_NONE;
	}
	if (OutHit) { *OutHit = Hit; }
	return ManagerRef->PieceFromHit(Hit);
}

void UAyCraftComponent::HandleImpact()
{
	if (Kind == EKind::Loose) { DoPourLoose(); return; }
	if (Active == AyItems::Shovel) { DoDig(false); }
	else if (Active == AyItems::Pickaxe) { DoDig(true); }
	else if (Active == AyItems::Rake) { DoRake(); }
	else if (Active == AyItems::Bucket || Active == AyItems::BucketWater) { DoBucket(); }
	else if (Active == AyItems::Saw) { DoSaw(); }
	else if (Active == AyItems::Chisel) { DoChisel(); }
	else if (Active == AyItems::Hammer) { DoHammer(); }
}

const FAyGroundFX* UAyCraftComponent::FindFX(EAyGround G) const
{
	return GroundFX.FindByPredicate([G](const FAyGroundFX& F) { return F.Ground == G; });
}

void UAyCraftComponent::PlayGroundFX(EAyGround G, const FVector& Point, const FVector& Normal, float Scale, bool bDig)
{
	const FAyGroundFX* FX = FindFX(G);
	if (!FX)
	{
		return;
	}
	const FVector ToPlayer = (GetOwner()->GetActorLocation() - Point).GetSafeNormal2D();
	const FVector Out = (Normal * 0.7f + ToPlayer * (bDig ? 0.45f : 0.1f) + FVector(0.f, 0.f, 0.5f)).GetSafeNormal();
	if (FX->Chunks.IsValid())
	{
		FAyDebrisParams P = FX->Chunks;
		P.Count = FMath::Max(1, FMath::RoundToInt(P.Count * Scale));
		AAyDebrisBurst::Spawn(GetWorld(), P, Point + Normal * 4.f, Out, FVector(14.f, 14.f, 4.f));
	}
	if (FX->Dust.IsValid())
	{
		AAyDebrisBurst::Spawn(GetWorld(), FX->Dust, Point + Normal * 8.f, FVector::UpVector, FVector(20.f, 20.f, 5.f));
	}
	if (USoundBase* S = bDig ? FX->DigSound.Get() : FX->PourSound.Get())
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, Point, 0.85f, FMath::FRandRange(0.92f, 1.08f));
	}
}

void UAyCraftComponent::Grant(const FAyGroundVolumes& Vol, const FVector& Where)
{
	AAyWorldCharacter* Char = GetCharacter();
	UAyInventoryComponent* Inv = Char ? Char->GetInventoryComponent() : nullptr;
	UAyTerrainSubsystem* T = Terrain();
	for (int32 g = 0; g < (int32)EAyGround::Count; ++g)
	{
		Bank[g] += Vol.Liters[g];
		const float Unit = g == (int32)EAyGround::Rock ? StoneLiters : ShovelLiters;
		while (Bank[g] >= Unit)
		{
			Bank[g] -= Unit;
			const FName Item = AyItems::FromGround((EAyGround)g);
			if (!Inv || Inv->AddItem(Item, 1) == 0)
			{
				if (T && g != (int32)EAyGround::Rock)
				{
					T->Deposit((EAyGround)g, Where + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 0.f), Unit, 28.f);
				}
				if (Char) { Char->ShowNotice(LOCTEXT("Full", "Inventaire plein"), 2.f); }
				continue;
			}
			if (g == (int32)EAyGround::Rock && Inv)
			{
				const float R = FMath::FRand();
				if (R < 0.06f) { Inv->AddItem(AyItems::Flint, 1); }
				else if (R < 0.09f) { Inv->AddItem(AyItems::Quartz, 1); }
			}
		}
	}
}

void UAyCraftComponent::DoDig(bool bPickaxe)
{
	FHitResult Hit;
	bool bTerrain;
	const bool bAny = TraceView(Reach, Hit, bTerrain);
	AAyWorldCharacter* Char = GetCharacter();
	FHitResult RockHit;
	if (bPickaxe && FindRock(RockHit) && (!bAny || RockHit.Distance <= Hit.Distance + 30.f) && HitRockInstance(RockHit))
	{
		return;
	}
	if (!bAny)
	{
		return;
	}
	if (bPickaxe && HitRockInstance(Hit))
	{
		return;
	}
	UAyTerrainSubsystem* T = Terrain();
	if (!bTerrain || !T)
	{
		if (RockHitSound) { UGameplayStatics::PlaySoundAtLocation(this, RockHitSound, Hit.ImpactPoint, 0.5f, 1.3f); }
		if (View.IsValid()) { View->ConfirmHit(0.6f); }
		return;
	}
	FVector Loc, Dir;
	Eye(Loc, Dir);
	bool bHitRock = false;
	const FAyGroundVolumes V = T->Dig(Hit.ImpactPoint, Dir, bPickaxe ? PickLiters : DigLiters, bPickaxe ? PickRadius : DigRadius, bPickaxe, bHitRock);
	if (V.Total() <= 0.05f)
	{
		if (bHitRock)
		{
			if (RockHitSound) { UGameplayStatics::PlaySoundAtLocation(this, RockHitSound, Hit.ImpactPoint, 0.8f, 1.15f); }
			if (RockChipsFX.IsValid()) { AAyDebrisBurst::Spawn(GetWorld(), RockChipsFX, Hit.ImpactPoint, Hit.ImpactNormal, FVector(3.f)); }
			if (View.IsValid()) { View->ConfirmHit(1.4f); }
			if (Char) { Char->ShowNotice(LOCTEXT("TooHard", "Roche : il faut la pioche"), 2.5f); Char->AddCameraKick(-0.6f, FMath::FRandRange(-0.8f, 0.8f), 0.3f); }
		}
		return;
	}
	Grant(V, Hit.ImpactPoint);
	const EAyGround Dom = V.Dominant();
	PlayGroundFX(Dom, Hit.ImpactPoint, Hit.ImpactNormal, FMath::Clamp(V.Total() / 40.f, 0.4f, 1.3f), true);
	if (Dom == EAyGround::Rock)
	{
		if (RockChipsFX.IsValid()) { AAyDebrisBurst::Spawn(GetWorld(), RockChipsFX, Hit.ImpactPoint, Hit.ImpactNormal, FVector(5.f)); }
		if (RockHitSound) { UGameplayStatics::PlaySoundAtLocation(this, RockHitSound, Hit.ImpactPoint, 0.8f, FMath::FRandRange(0.95f, 1.05f)); }
	}
	if (View.IsValid()) { View->ConfirmHit(bPickaxe ? 0.5f : 0.2f); }
	if (Char) { Char->AddCameraKick(bPickaxe ? -0.7f : -0.45f, FMath::FRandRange(-0.4f, 0.4f), bPickaxe ? 0.5f : 0.3f); }
}

bool UAyCraftComponent::FindRock(FHitResult& OutHit) const
{
	UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	if (Now - RockRefreshTime > 10.f)
	{
		RockRefreshTime = Now;
		RockComponents.Reset();
		for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
		{
			UInstancedStaticMeshComponent* C = *It;
			const UStaticMesh* Mesh = C->GetStaticMesh();
			if (C->GetWorld() == World && C->IsRegistered() && Mesh && C->GetInstanceCount() > 0
				&& Rocks.ContainsByPredicate([Mesh](const FAyBreakableRock& R) { return R.Mesh == Mesh; }))
			{
				RockComponents.Add(C);
			}
		}
	}
	FVector Loc, Dir;
	Eye(Loc, Dir);
	float BestT = Reach + 1.f;
	for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& W : RockComponents)
	{
		UInstancedStaticMeshComponent* C = W.Get();
		if (!C || !C->Bounds.GetBox().ExpandBy(Reach).IsInside(Loc))
		{
			continue;
		}
		const FBoxSphereBounds MB = C->GetStaticMesh()->GetBounds();
		for (const int32 Idx : C->GetInstancesOverlappingSphere(Loc + Dir * Reach * 0.5f, Reach * 0.5f + 400.f, true))
		{
			FTransform T;
			if (!C->GetInstanceTransform(Idx, T, true) || T.GetScale3D().IsNearlyZero(0.01))
			{
				continue;
			}
			const FVector Center = T.TransformPosition(MB.Origin);
			const float R = MB.SphereRadius * T.GetScale3D().GetMax() * 0.62f;
			const FVector L = Center - Loc;
			const float Tc = FVector::DotProduct(L, Dir);
			const float D2 = L.SizeSquared() - Tc * Tc;
			if (Tc < 0.f || D2 > R * R)
			{
				continue;
			}
			const float Th = FMath::Max(Tc - FMath::Sqrt(R * R - D2), 0.f);
			if (Th < BestT)
			{
				BestT = Th;
				OutHit = FHitResult();
				OutHit.bBlockingHit = true;
				OutHit.Component = C;
				OutHit.Item = Idx;
				OutHit.ImpactPoint = Loc + Dir * BestT;
				OutHit.Location = OutHit.ImpactPoint;
				OutHit.ImpactNormal = (FVector(OutHit.ImpactPoint) - Center).GetSafeNormal();
				OutHit.Distance = BestT;
			}
		}
	}
	return BestT <= Reach;
}

bool UAyCraftComponent::HitRockInstance(const FHitResult& Hit)
{
	UInstancedStaticMeshComponent* ISM = Cast<UInstancedStaticMeshComponent>(Hit.GetComponent());
	if (!ISM || Hit.Item == INDEX_NONE || ISM->GetOwner() == ManagerRef.Get())
	{
		return false;
	}
	const UStaticMesh* Mesh = ISM->GetStaticMesh();
	const FAyBreakableRock* Def = Rocks.FindByPredicate([Mesh](const FAyBreakableRock& R) { return R.Mesh == Mesh; });
	if (!Def)
	{
		return false;
	}
	FTransform T;
	if (!ISM->GetInstanceTransform(Hit.Item, T, true) || T.GetScale3D().IsNearlyZero(0.01))
	{
		return false;
	}
	const float Radius = Mesh->GetBounds().SphereRadius * T.GetScale3D().GetMax();
	const int32 Needed = FMath::Clamp(FMath::RoundToInt(Def->HitsPerMeter * Radius / 100.f), 2, 40);
	int32& Hits = RockHits.FindOrAdd(TPair<TWeakObjectPtr<UInstancedStaticMeshComponent>, int32>(ISM, Hit.Item));
	++Hits;
	AAyWorldCharacter* Char = GetCharacter();
	if (RockChipsFX.IsValid()) { AAyDebrisBurst::Spawn(GetWorld(), RockChipsFX, Hit.ImpactPoint, Hit.ImpactNormal, FVector(4.f)); }
	if (RockDustFX.IsValid()) { AAyDebrisBurst::Spawn(GetWorld(), RockDustFX, Hit.ImpactPoint + Hit.ImpactNormal * 6.f, Hit.ImpactNormal, FVector(8.f)); }
	if (RockHitSound) { UGameplayStatics::PlaySoundAtLocation(this, RockHitSound, Hit.ImpactPoint, 0.9f, FMath::FRandRange(0.9f, 1.08f)); }
	if (View.IsValid()) { View->ConfirmHit(1.2f); }
	if (Char) { Char->AddCameraKick(-0.8f, FMath::FRandRange(-0.6f, 0.6f), 0.5f); }
	FAyGroundVolumes V;
	V.Liters[(int32)EAyGround::Rock] = StoneLiters;
	Grant(V, Hit.ImpactPoint);
	if (Hits < Needed)
	{
		return true;
	}
	RockHits.Remove(TPair<TWeakObjectPtr<UInstancedStaticMeshComponent>, int32>(ISM, Hit.Item));
	const FVector Center = ISM->Bounds.Origin.IsZero() ? T.GetLocation() : T.TransformPosition(Mesh->GetBounds().Origin);
	FTransform Hidden = T;
	Hidden.SetScale3D(FVector(0.001f));
	ISM->UpdateInstanceTransform(Hit.Item, Hidden, true, true, true);
	if (RockChipsFX.IsValid())
	{
		FAyDebrisParams P = RockChipsFX;
		P.Count = FMath::Min(P.Count * 5, 200);
		P.Speed *= 1.4f;
		P.ConeAngle = 80.f;
		AAyDebrisBurst::Spawn(GetWorld(), P, Center, FVector::UpVector, FVector(Radius * 0.5f));
	}
	if (RockDustFX.IsValid())
	{
		FAyDebrisParams P = RockDustFX;
		P.Count = FMath::Min(P.Count * 4, 120);
		AAyDebrisBurst::Spawn(GetWorld(), P, Center, FVector::UpVector, FVector(Radius * 0.6f));
	}
	if (RockBreakSound) { UGameplayStatics::PlaySoundAtLocation(this, RockBreakSound, Center, 1.f); }
	if (Char) { Char->AddCameraKick(-1.5f, FMath::FRandRange(-1.f, 1.f), 1.2f); }
	AAyBuildManager* M = Manager();
	const int32 StoneDef = M ? M->FindDef(AyItems::Stone) : INDEX_NONE;
	UAyTerrainSubsystem* Ter = Terrain();
	if (StoneDef != INDEX_NONE)
	{
		const int32 Count = FMath::Clamp(FMath::RoundToInt(Radius / 25.f), 3, 9);
		for (int32 i = 0; i < Count; ++i)
		{
			const FVector2D Off = FVector2D(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)).GetSafeNormal() * FMath::FRandRange(0.2f, 0.9f) * Radius;
			FVector Ground(Center.X + Off.X, Center.Y + Off.Y, Center.Z);
			FHitResult Down;
			if (Ter && Ter->TraceTerrain(Ground + FVector(0.f, 0.f, 400.f), Ground - FVector(0.f, 0.f, 800.f), Down, GetOwner()))
			{
				Ground = Down.ImpactPoint;
			}
			const FAyPieceDef& D = M->GetDefs()[StoneDef];
			const FQuat Q = FRotationMatrix::MakeFromZX(Down.bBlockingHit ? FVector(Down.ImpactNormal) : FVector::UpVector, FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f)).ToQuat();
			const FTransform To(Q, Ground + Q.GetUpVector() * D.Size.Z * 0.4f);
			const FTransform From(FQuat(FMath::VRand(), FMath::FRandRange(0.f, PI)), Center + FVector(Off.X, Off.Y, 0.f) * 0.3f);
			if (AAySettlingPiece* S = GetWorld()->SpawnActor<AAySettlingPiece>(AAySettlingPiece::StaticClass(), From))
			{
				S->Init(StoneDef, D, From, To);
			}
		}
	}
	return true;
}

void UAyCraftComponent::DoRake()
{
	FHitResult Hit;
	bool bTerrain;
	UAyTerrainSubsystem* T = Terrain();
	if (!T || !TraceView(Reach, Hit, bTerrain) || !bTerrain)
	{
		return;
	}
	AAyWorldCharacter* Char = GetCharacter();
	UAyInventoryComponent* Inv = Char ? Char->GetInventoryComponent() : nullptr;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastRakeTime > 1.6f)
	{
		RakeZ = Hit.ImpactPoint.Z;
		if (Char) { Char->ShowNotice(FText::Format(LOCTEXT("RakeLevel", "Niveau fixé : {0} m"), FText::AsNumber(FMath::RoundToInt(RakeZ) / 100.f)), 1.5f); }
	}
	LastRakeTime = Now;
	EAyGround Fill = EAyGround::Soil;
	int32 Have = 0;
	for (const FName& Item : { AyItems::Soil, AyItems::Gravel, AyItems::Sand, AyItems::Clay, AyItems::Snow })
	{
		if (Inv && Inv->CountItem(Item) > 0)
		{
			AyItems::ToGround(Item, Fill);
			Have = Inv->CountItem(Item);
			break;
		}
	}
	const float FillLiters = FMath::Min(Have * ShovelLiters + FMath::Max(Bank[(int32)Fill], 0.f), 200.f);
	FAyGroundVolumes Removed;
	const float Used = T->Flatten(Hit.ImpactPoint, 135.f, RakeZ, 15.f, Fill, FillLiters, Removed);
	Bank[(int32)Fill] -= Used;
	while (Bank[(int32)Fill] < 0.f && Inv && Inv->RemoveItem(AyItems::FromGround(Fill), 1) > 0)
	{
		Bank[(int32)Fill] += ShovelLiters;
	}
	Bank[(int32)Fill] = FMath::Max(Bank[(int32)Fill], 0.f);
	Grant(Removed, Hit.ImpactPoint);
	const EAyGround G = T->GetSurfaceGround(Hit.ImpactPoint);
	PlayGroundFX(G, Hit.ImpactPoint, Hit.ImpactNormal, 0.35f, true);
	if (View.IsValid()) { View->ConfirmHit(0.25f); }
}

void UAyCraftComponent::DoBucket()
{
	AAyWorldCharacter* Char = GetCharacter();
	UAyInventoryComponent* Inv = Char ? Char->GetInventoryComponent() : nullptr;
	UAyTerrainSubsystem* T = Terrain();
	if (!Inv)
	{
		return;
	}
	FVector Loc, Dir;
	Eye(Loc, Dir);
	FHitResult Hit;
	bool bTerrain;
	const bool bHitAny = TraceView(Reach, Hit, bTerrain);
	const FVector End = bHitAny ? FVector(Hit.ImpactPoint) : Loc + Dir * Reach;
	const int32 Slot = Inv->GetActiveSlot();
	if (Active == AyItems::Bucket)
	{
		bool bFound = false;
		FVector Surface = End;
		if (T && bHitAny && T->GetWaterDepth(End) > 3.f && T->TakeWater(End, BucketLiters) > BucketLiters * 0.3f)
		{
			bFound = true;
		}
		for (TActorIterator<AWaterBody> It(GetWorld()); It && !bFound; ++It)
		{
			const UWaterBodyComponent* WB = It->GetWaterBodyComponent();
			if (!WB || !WB->Bounds.GetBox().ExpandBy(50.f).IsInsideXY(End))
			{
				continue;
			}
			for (float S = 0.f; S <= 1.f && !bFound; S += 0.1f)
			{
				const FVector P = FMath::Lerp(Loc + Dir * 60.f, End, S);
				FVector Surf, N, Vel;
				float Depth = 0.f;
				if (WB->GetWaterSurfaceInfoAtLocation(P, Surf, N, Vel, Depth, false) && P.Z < Surf.Z && Surf.Z - End.Z > 4.f)
				{
					bFound = true;
					Surface = FVector(P.X, P.Y, Surf.Z);
				}
			}
		}
		if (!bFound)
		{
			Char->ShowNotice(LOCTEXT("NoWater", "Pas d'eau ici"), 1.5f);
			return;
		}
		Inv->ReplaceInSlot(Slot, AyItems::BucketWater, 1);
		if (WaterFX.IsValid()) { AAyDebrisBurst::Spawn(GetWorld(), WaterFX, Surface, FVector::UpVector, FVector(10.f)); }
		if (WaterFillSound) { UGameplayStatics::PlaySoundAtLocation(this, WaterFillSound, Surface, 0.9f); }
		return;
	}
	if (T && bHitAny && bTerrain)
	{
		T->AddWater(End, BucketLiters, 35.f);
	}
	if (WaterFX.IsValid())
	{
		FAyDebrisParams P = WaterFX;
		P.Count *= 2;
		const FVector From = View.IsValid() ? View->GetViewModelLocation() : Loc + Dir * 50.f;
		AAyDebrisBurst::Spawn(GetWorld(), P, From, (End - From).GetSafeNormal(), FVector(5.f), (End - From) * 0.3f);
	}
	if (WaterPourSound) { UGameplayStatics::PlaySoundAtLocation(this, WaterPourSound, End, 0.9f); }
	Inv->ReplaceInSlot(Slot, AyItems::Bucket, 1);
}

void UAyCraftComponent::DoPourLoose()
{
	AAyWorldCharacter* Char = GetCharacter();
	UAyInventoryComponent* Inv = Char ? Char->GetInventoryComponent() : nullptr;
	EAyGround G;
	if (!Inv || !AyItems::ToGround(Active, G))
	{
		return;
	}
	FHitResult Hit;
	bool bTerrain;
	if (!TraceView(Reach + 120.f, Hit, bTerrain) || !bTerrain)
	{
		Char->ShowNotice(LOCTEXT("PourGround", "Verser sur le sol"), 1.5f);
		return;
	}
	const int32 Units = Inv->RemoveItem(Active, FMath::Max(PourUnits, 1));
	if (Units <= 0)
	{
		return;
	}
	const FVector Target = Hit.ImpactPoint;
	const FVector From = View.IsValid() ? View->GetViewModelLocation() + FVector(0.f, 0.f, 10.f) : Target + FVector(0.f, 0.f, 80.f);
	constexpr float Flight = 0.4f;
	const FVector D = Target - From;
	const FVector Vel(D.X / Flight, D.Y / Flight, (D.Z + 0.5f * 980.f * Flight * Flight) / Flight);
	if (const FAyGroundFX* FX = FindFX(G))
	{
		if (FX->Stream.IsValid())
		{
			FAyDebrisParams P = FX->Stream;
			P.Speed = FVector2D(Vel.Size() * 0.9f, Vel.Size() * 1.05f);
			P.ConeAngle = 6.f;
			AAyDebrisBurst::Spawn(GetWorld(), P, From, Vel.GetSafeNormal(), FVector(6.f));
		}
	}
	PendingPours.Add({ (float)GetWorld()->GetTimeSeconds() + Flight, G, Target, Units * ShovelLiters });
	if (View.IsValid()) { View->ConfirmHit(0.15f); }
}

void UAyCraftComponent::DoSaw()
{
	FHitResult Hit;
	const int32 Id = TargetPiece(&Hit);
	AAyBuildManager* M = ManagerRef.Get();
	const FAyPlacedPiece* P = M ? M->GetPiece(Id) : nullptr;
	AAyWorldCharacter* Char = GetCharacter();
	if (!P)
	{
		return;
	}
	const FName Item = M->GetDefs()[P->Def].Item;
	if (Item != AyItems::Wood && Item != AyItems::Plank)
	{
		if (Char) { Char->ShowNotice(LOCTEXT("SawWhat", "La scie travaille les rondins et les planches posés"), 2.f); }
		return;
	}
	if (Id != WorkPiece) { WorkPiece = Id; WorkStrokes = 0; }
	++WorkStrokes;
	if (SawdustFX.IsValid()) { AAyDebrisBurst::Spawn(GetWorld(), SawdustFX, Hit.ImpactPoint, FVector::UpVector, FVector(6.f)); }
	if (SawSound) { UGameplayStatics::PlaySoundAtLocation(this, SawSound, Hit.ImpactPoint, 0.9f, FMath::FRandRange(0.95f, 1.05f)); }
	if (View.IsValid()) { View->ConfirmHit(0.2f); }
	const int32 Needed = Item == AyItems::Wood ? 2 : 1;
	if (WorkStrokes < Needed)
	{
		return;
	}
	WorkPiece = INDEX_NONE;
	WorkStrokes = 0;
	const FTransform T = P->Transform;
	M->RemovePiece(Id);
	UAyInventoryComponent* Inv = Char ? Char->GetInventoryComponent() : nullptr;
	if (Item == AyItems::Wood)
	{
		const int32 PlankDef = M->FindDef(AyItems::Plank);
		if (PlankDef != INDEX_NONE)
		{
			const FVector PS = M->GetDefs()[PlankDef].Size;
			const FQuat Yaw(FVector::UpVector, FMath::DegreesToRadians(T.Rotator().Yaw));
			const float Bottom = T.GetLocation().Z - M->GetDefs()[M->FindDef(AyItems::Wood)].Size.Z * 0.5f;
			for (int32 k = 0; k < 4; ++k)
			{
				const FVector Off = Yaw.RotateVector(FVector(0.f, (k % 2 - 0.5f) * (PS.Y + 0.5f), 0.f));
				M->AddPiece(PlankDef, FTransform(Yaw, FVector(T.GetLocation().X, T.GetLocation().Y, Bottom + PS.Z * (0.5f + k / 2)) + Off));
			}
		}
		if (Inv) { Inv->AddItem(AyItems::Bark, 1); }
	}
	else if (Inv)
	{
		Inv->AddItem(AyItems::Handle, 2);
	}
	if (Char) { Char->AddCameraKick(-0.3f, 0.f, 0.2f); }
}

void UAyCraftComponent::DoChisel()
{
	FHitResult Hit;
	const int32 Id = TargetPiece(&Hit);
	AAyBuildManager* M = ManagerRef.Get();
	const FAyPlacedPiece* P = M ? M->GetPiece(Id) : nullptr;
	AAyWorldCharacter* Char = GetCharacter();
	if (!P)
	{
		return;
	}
	if (M->GetDefs()[P->Def].Item != AyItems::Stone)
	{
		if (Char) { Char->ShowNotice(LOCTEXT("ChiselWhat", "Le ciseau taille les pierres brutes posées"), 2.f); }
		return;
	}
	if (Id != WorkPiece) { WorkPiece = Id; WorkStrokes = 0; }
	++WorkStrokes;
	if (RockChipsFX.IsValid())
	{
		FAyDebrisParams C = RockChipsFX;
		C.Count = FMath::Max(3, C.Count / 2);
		AAyDebrisBurst::Spawn(GetWorld(), C, Hit.ImpactPoint, Hit.ImpactNormal, FVector(3.f));
	}
	if (RockDustFX.IsValid()) { AAyDebrisBurst::Spawn(GetWorld(), RockDustFX, Hit.ImpactPoint, Hit.ImpactNormal, FVector(4.f)); }
	if (ChiselSound) { UGameplayStatics::PlaySoundAtLocation(this, ChiselSound, Hit.ImpactPoint, 0.9f, FMath::FRandRange(0.95f, 1.1f)); }
	if (View.IsValid()) { View->ConfirmHit(0.7f); }
	if (WorkStrokes < 2)
	{
		return;
	}
	WorkPiece = INDEX_NONE;
	WorkStrokes = 0;
	const FTransform T = P->Transform;
	const FVector StoneSize = M->GetDefs()[P->Def].Size;
	M->RemovePiece(Id);
	const int32 BrickDef = M->FindDef(AyItems::StoneBrick);
	if (BrickDef != INDEX_NONE)
	{
		const FVector BS = M->GetDefs()[BrickDef].Size;
		const FQuat Yaw(FVector::UpVector, FMath::DegreesToRadians(T.Rotator().Yaw));
		const FVector L = T.GetLocation() - FVector(0.f, 0.f, StoneSize.Z * 0.4f - BS.Z * 0.5f);
		M->AddPiece(BrickDef, FTransform(Yaw, L));
	}
	if (Char) { Char->AddCameraKick(-0.4f, 0.f, 0.2f); }
}

void UAyCraftComponent::DoHammer()
{
	FHitResult Hit;
	const int32 Id = TargetPiece(&Hit);
	AAyBuildManager* M = ManagerRef.Get();
	const FAyPlacedPiece* P = M ? M->GetPiece(Id) : nullptr;
	if (!P)
	{
		return;
	}
	const FAyPieceDef Def = M->GetDefs()[P->Def];
	const FVector At = P->Transform.GetLocation();
	M->RemovePiece(Id);
	AAyWorldCharacter* Char = GetCharacter();
	if (UAyInventoryComponent* Inv = Char ? Char->GetInventoryComponent() : nullptr)
	{
		Inv->AddItem(Def.Item, 1);
	}
	if (Def.BreakFX.IsValid()) { AAyDebrisBurst::Spawn(GetWorld(), Def.BreakFX, At, FVector::UpVector, Def.Size * 0.4f); }
	if (USoundBase* S = Def.BreakSound ? Def.BreakSound.Get() : HammerSound.Get())
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, At, 0.9f, FMath::FRandRange(0.95f, 1.05f));
	}
	if (View.IsValid()) { View->ConfirmHit(0.8f); }
	if (Char) { Char->AddCameraKick(-0.5f, FMath::FRandRange(-0.4f, 0.4f), 0.3f); }
}

bool UAyCraftComponent::TryInteract()
{
	FHitResult Hit;
	bool bTerrain;
	if (!TraceView(Reach, Hit, bTerrain))
	{
		return false;
	}
	if (AAyBuildDoor* Door = Cast<AAyBuildDoor>(Hit.GetActor()))
	{
		Door->Toggle();
		return true;
	}
	return false;
}

bool UAyCraftComponent::ComputePlacement(int32 DefIndex, FTransform& Out) const
{
	const AAyBuildManager* M = ManagerRef.Get();
	if (!M || !M->GetDefs().IsValidIndex(DefIndex))
	{
		return false;
	}
	const FAyPieceDef& D = M->GetDefs()[DefIndex];
	FHitResult Hit;
	bool bTerrain;
	if (!TraceView(BuildReach, Hit, bTerrain))
	{
		return false;
	}
	const FVector Half = D.Size * 0.5f;
	const float Tilt = D.bCanTilt ? TiltAngles[TiltStep] : 0.f;
	const FQuat Rel(FRotator(Tilt, UserYaw, 0.f));

	if (D.Mode == EAyPlaceMode::Physics)
	{
		const FRandomStream Rand(FMath::FloorToInt(LastPlaceTime * 1000.f) + DefIndex);
		const FVector N = Hit.ImpactNormal;
		const FQuat Q = FRotationMatrix::MakeFromZX(N, FVector(Rand.FRandRange(-1.f, 1.f), Rand.FRandRange(-1.f, 1.f), 0.f)).ToQuat()
			* FQuat(FRotator(Rand.FRandRange(-12.f, 12.f), 0.f, Rand.FRandRange(-12.f, 12.f)));
		Out = FTransform(Q, FVector(Hit.ImpactPoint) + N * Half.Z * 0.8f);
		return true;
	}

	const int32 Other = M->PieceFromHit(Hit);
	const FAyPlacedPiece* P = M->GetPiece(Other);
	if (P)
	{
		const FAyPieceDef& PD = M->GetDefs()[P->Def];
		const FTransform& PT = P->Transform;
		const FQuat PQ = PT.GetRotation();
		const FVector PHalf = PD.Size * 0.5f;
		const FVector Ln = PQ.UnrotateVector(Hit.ImpactNormal);
		int32 Axis = 0;
		for (int32 k = 1; k < 3; ++k) { if (FMath::Abs(Ln[k]) > FMath::Abs(Ln[Axis])) { Axis = k; } }
		const float Sign = Ln[Axis] >= 0.f ? 1.f : -1.f;
		const FVector Ext = RotatedHalf(Rel, Half);
		FVector C = FVector::ZeroVector;
		float Stack = 1.f;
		if (Axis == 2 && Sign > 0.f && D.Mode == EAyPlaceMode::Log && PD.Mode == EAyPlaceMode::Log)
		{
			Stack = D.StackFactor;
		}
		C[Axis] = Sign * (PHalf[Axis] + Ext[Axis]) * Stack;
		const FVector HitL = PQ.UnrotateVector(FVector(Hit.ImpactPoint) - PT.GetLocation());
		for (int32 k = 0; k < 3; ++k)
		{
			if (k == Axis) { continue; }
			const float Step = FMath::Max(Ext[k], 2.f);
			const float Lim = PHalf[k] + Ext[k] - Step * 0.5f;
			C[k] = FMath::Clamp(FMath::RoundToFloat(HitL[k] / Step) * Step, -Lim, Lim);
			if (PD.Mode == EAyPlaceMode::Log && D.Mode == EAyPlaceMode::Log && Axis == 2)
			{
				const float End = PHalf[k] - Ext[k];
				if (End > 1.f) { C[k] = FMath::Abs(HitL[k]) > End * 0.5f ? FMath::Sign(HitL[k]) * End : 0.f; }
			}
		}
		Out = FTransform(PQ * Rel, PT.GetLocation() + PQ.RotateVector(C));
		return true;
	}

	FVector Loc, Dir;
	Eye(Loc, Dir);
	const float ViewYaw = FMath::RoundToFloat(Dir.Rotation().Yaw / 15.f) * 15.f + 90.f;
	const FQuat Q = FQuat(FRotator(0.f, ViewYaw, 0.f)) * Rel;
	const FVector Ext = RotatedHalf(Q, Half);
	const float Sink = D.Mode == EAyPlaceMode::Log ? 0.12f : 0.f;
	Out = FTransform(Q, FVector(Hit.ImpactPoint) + FVector(0.f, 0.f, Ext.Z * (1.f - Sink)));
	return true;
}

void UAyCraftComponent::UpdateGhost()
{
	if (Kind != EKind::Piece || !Ghost || GhostDef == INDEX_NONE)
	{
		if (Ghost && Ghost->IsVisible()) { Ghost->SetVisibility(false); }
		return;
	}
	FTransform T;
	if (!ComputePlacement(GhostDef, T))
	{
		Ghost->SetVisibility(false);
		bGhostValid = false;
		return;
	}
	const FAyPieceDef& D = ManagerRef->GetDefs()[GhostDef];
	const float NowG = GetWorld()->GetTimeSeconds();
	if (D.Mode != EAyPlaceMode::Physics && D.Mode != EAyPlaceMode::Door && LastPlacedDef == GhostDef && NowG - LastPrimaryTime < 0.6f && NowG - LastPlaceTime < 2.f)
	{
		const FQuat Q = LastPlaced.GetRotation();
		const FVector AxisX = Q.GetForwardVector();
		const float Along = FVector::DotProduct(T.GetLocation() - LastPlaced.GetLocation(), AxisX);
		if (FMath::Abs(Along) > D.Size.X * 0.35f && FMath::Abs(Along) < D.Size.X * 2.f)
		{
			T = FTransform(Q, LastPlaced.GetLocation() + AxisX * FMath::Sign(Along) * D.Size.X);
		}
		else
		{
			T = FTransform(Q, LastPlaced.GetLocation());
		}
	}
	const FVector Shrink = D.Mode == EAyPlaceMode::Log ? FVector(0.85f, 0.6f, 0.55f) : FVector(0.85f);
	bool bValid = D.Mode == EAyPlaceMode::Physics || !ManagerRef->Overlaps(T, D.Size * 0.5f * Shrink);
	if (const AAyWorldCharacter* Char = GetCharacter())
	{
		const FVector Rel = T.GetLocation() - Char->GetActorLocation();
		const FVector Ext = RotatedHalf(T.GetRotation(), D.Size * 0.5f);
		const float R = Char->GetCapsuleComponent()->GetScaledCapsuleRadius(), H = Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		if (FMath::Abs(Rel.X) < Ext.X + R - 4.f && FMath::Abs(Rel.Y) < Ext.Y + R - 4.f && FMath::Abs(Rel.Z) < Ext.Z + H - 4.f)
		{
			bValid = false;
		}
	}
	bGhostValid = bValid;
	GhostTransform = T;
	Ghost->SetWorldTransform(T);
	Ghost->SetVisibility(true);
	if (GhostMID)
	{
		GhostMID->SetVectorParameterValue(TEXT("Color"), bValid ? FLinearColor(0.75f, 0.95f, 1.f, 0.35f) : FLinearColor(1.f, 0.25f, 0.15f, 0.35f));
	}
}

void UAyCraftComponent::PlacePiece()
{
	const float Now = GetWorld()->GetTimeSeconds();
	AAyBuildManager* M = Manager();
	AAyWorldCharacter* Char = GetCharacter();
	UAyInventoryComponent* Inv = Char ? Char->GetInventoryComponent() : nullptr;
	if (!M || !Inv || !bGhostValid || GhostDef == INDEX_NONE || Now - LastPlaceTime < PlaceInterval)
	{
		return;
	}
	if (Now - LastPlaceTime < 0.4f && GhostTransform.GetLocation().Equals(LastPlaced.GetLocation(), 4.f))
	{
		return;
	}
	if (Inv->RemoveItem(Active, 1) <= 0)
	{
		return;
	}
	const FAyPieceDef& D = M->GetDefs()[GhostDef];
	LastPlaceTime = Now;
	LastPlaced = GhostTransform;
	LastPlacedDef = GhostDef;
	if (D.Mode == EAyPlaceMode::Physics)
	{
		FVector Loc, Dir;
		Eye(Loc, Dir);
		const FTransform From(FQuat(FMath::VRand(), FMath::FRandRange(0.f, PI)), Loc + Dir * 45.f - FVector(0.f, 0.f, 25.f));
		if (AAySettlingPiece* S = GetWorld()->SpawnActor<AAySettlingPiece>(AAySettlingPiece::StaticClass(), From))
		{
			S->Init(GhostDef, D, From, GhostTransform);
		}
		return;
	}
	M->AddPiece(GhostDef, GhostTransform);
	if (D.PlaceSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, D.PlaceSound, GhostTransform.GetLocation(), 0.85f, FMath::FRandRange(0.94f, 1.06f));
	}
	if (Char) { Char->AddCameraKick(-0.2f, 0.f, 0.15f); }
}

bool UAyCraftComponent::GetPrompt(FText& OutAction, FText& OutHint) const
{
	OutHint = FText::GetEmpty();
	const AAyWorldCharacter* Char = GetCharacter();
	const UAyInventoryComponent* Inv = Char ? Char->GetInventoryComponent() : nullptr;
	auto ItemName = [Inv](FName Item)
	{
		const FAyItemDef* D = Inv ? Inv->FindDef(Item) : nullptr;
		return D ? D->DisplayName : FText::FromName(Item);
	};
	if (Kind == EKind::Piece)
	{
		OutAction = FText::Format(LOCTEXT("Place", "Poser : {0}"), ItemName(Active));
		const bool bTilt = ManagerRef.IsValid() && ManagerRef->GetDefs().IsValidIndex(GhostDef) && ManagerRef->GetDefs()[GhostDef].bCanTilt;
		OutHint = bTilt ? LOCTEXT("HintTilt", "Tourner, incliner : voir le sac") : FText::GetEmpty();
		return bGhostValid;
	}
	if (Kind == EKind::Loose)
	{
		OutAction = FText::Format(LOCTEXT("Pour", "Verser : {0}"), ItemName(Active));
		return true;
	}
	if (Kind == EKind::House)
	{
		if (HouseQueueNext < HouseQueue.Num())
		{
			OutAction = FText::Format(LOCTEXT("HouseBuilding", "Construction : {0} / {1}"), FText::AsNumber(HouseQueueNext), FText::AsNumber(HouseQueue.Num()));
			return true;
		}
		OutAction = bHouseSiteValid ? LOCTEXT("HouseHere", "Bâtir la maison ici") : LOCTEXT("HouseSlope", "Terrain trop pentu ici");
		OutHint = LOCTEXT("HouseHint", "R tourne la maison · la porte fait face à toi");
		return true;
	}
	if (Kind != EKind::Tool)
	{
		return false;
	}
	FHitResult Hit;
	bool bTerrain = false;
	const bool bAny = TraceView(Reach, Hit, bTerrain);
	const AAyBuildManager* M = ManagerRef.Get();
	const FAyPlacedPiece* P = (bAny && M) ? M->GetPiece(M->PieceFromHit(Hit)) : nullptr;
	const FName PieceItem = P ? M->GetDefs()[P->Def].Item : NAME_None;
	const UAyTerrainSubsystem* T = Terrain();
	if (Active == AyItems::Shovel && bTerrain && T)
	{
		OutAction = FText::Format(LOCTEXT("Dig", "Creuser ({0})"), GroundName(T->GetSurfaceGround(Hit.ImpactPoint)));
		return true;
	}
	FHitResult RockHit;
	if (Active == AyItems::Pickaxe && FindRock(RockHit) && (!bAny || RockHit.Distance <= Hit.Distance + 30.f))
	{
		OutAction = LOCTEXT("BreakRock", "Casser la roche");
		return true;
	}
	if (Active == AyItems::Pickaxe && bAny)
	{
		const UInstancedStaticMeshComponent* ISM = Cast<UInstancedStaticMeshComponent>(Hit.GetComponent());
		const UStaticMesh* Mesh = ISM ? ISM->GetStaticMesh() : nullptr;
		if (Mesh && Rocks.ContainsByPredicate([Mesh](const FAyBreakableRock& R) { return R.Mesh == Mesh; }))
		{
			OutAction = LOCTEXT("BreakRock", "Casser la roche");
			return true;
		}
		if (bTerrain)
		{
			OutAction = LOCTEXT("Pick", "Piocher");
			return true;
		}
	}
	if (Active == AyItems::Rake && bTerrain)
	{
		OutAction = LOCTEXT("Rake", "Aplanir");
		OutHint = LOCTEXT("RakeHint", "Le premier coup fixe le niveau ; comble avec la terre du sac");
		return true;
	}
	if (Active == AyItems::BucketWater)
	{
		OutAction = LOCTEXT("PourWater", "Verser l'eau");
		return true;
	}
	if (Active == AyItems::Bucket)
	{
		OutAction = LOCTEXT("FillBucket", "Puiser de l'eau");
		OutHint = LOCTEXT("FillHint", "Lac, rivière ou trou rempli");
		return true;
	}
	if (Active == AyItems::Saw && (PieceItem == AyItems::Wood || PieceItem == AyItems::Plank))
	{
		OutAction = PieceItem == AyItems::Wood ? LOCTEXT("SawLog", "Scier en planches") : LOCTEXT("SawPlank", "Scier en manches");
		return true;
	}
	if (Active == AyItems::Chisel && PieceItem == AyItems::Stone)
	{
		OutAction = LOCTEXT("Carve", "Tailler en pierre de taille");
		return true;
	}
	if (Active == AyItems::Hammer && P)
	{
		OutAction = FText::Format(LOCTEXT("Dismantle", "Démonter : {0}"), ItemName(PieceItem));
		return true;
	}
	return false;
}

void UAyCraftComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateGhost();
	UpdateHouseGhost();
	TickHouseQueue(DeltaTime);
	AutosaveTimer += DeltaTime;
	if (bLoaded && AutosaveInterval > 0.f && AutosaveTimer >= AutosaveInterval)
	{
		AutosaveTimer = 0.f;
		const UAyTerrainSubsystem* T = Terrain();
		const AAyBuildManager* M = ManagerRef.Get();
		const AAyWorldCharacter* Char = GetCharacter();
		const bool bChanged = (T && T->GetChangeCounter() != SavedTerrainCounter) || (M && M->GetChangeCounter() != SavedPieceCounter)
			|| (Char && Char->GetInventoryComponent() && Char->GetInventoryComponent()->GetLastChangeTime() != SavedInventoryTime);
		if (bChanged)
		{
			SaveCraft();
		}
	}
	const float NowP = GetWorld()->GetTimeSeconds();
	for (int32 i = PendingPours.Num() - 1; i >= 0; --i)
	{
		if (NowP < PendingPours[i].Time)
		{
			continue;
		}
		const FPendingPour P = PendingPours[i];
		PendingPours.RemoveAt(i);
		if (UAyTerrainSubsystem* T = Terrain())
		{
			T->Deposit(P.Ground, P.Point, P.Liters, 26.f + 8.f * FMath::Sqrt(P.Liters / ShovelLiters));
			PlayGroundFX(P.Ground, P.Point, FVector::UpVector, 0.5f + 0.2f * P.Liters / ShovelLiters, false);
		}
	}
}

#undef LOCTEXT_NAMESPACE
