#include "UI/AyWorldMap.h"
#include "AyWorldCharacter.h"
#include "Riding/AyHorse.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "TextureResource.h"
#include "AyWorld.h"

UAyMapSubsystem* UAyMapSubsystem::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UAyMapSubsystem>() : nullptr;
}

bool UAyMapSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UAyMapSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAyMapSubsystem, STATGROUP_Tickables);
}

void UAyMapSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Data = LoadObject<UAyWorldMapData>(nullptr, TEXT("/Game/UI/Map/DA_WorldMap.DA_WorldMap"));
	if (!Data)
	{
		return;
	}
	Fog.Init(0, Res * Res);
	Found.Init(false, Data->Regions.Num());
	FogTexture = UTexture2D::CreateTransient(Res, Res, PF_G8, TEXT("T_MapFog"));
	FogTexture->SRGB = false;
	FogTexture->Filter = TF_Bilinear;
	FogTexture->AddressX = TA_Clamp;
	FogTexture->AddressY = TA_Clamp;
	FogTexture->UpdateResource();
	bDirty = true;
}

FVector2D UAyMapSubsystem::WorldToUV(const FVector& World) const
{
	if (!Data)
	{
		return FVector2D(0.5f, 0.5f);
	}
	const FVector2D Size = Data->WorldMax - Data->WorldMin;
	return FVector2D((World.Y - Data->WorldMin.Y) / FMath::Max(Size.Y, 1.f), (Data->WorldMax.X - World.X) / FMath::Max(Size.X, 1.f));
}

void UAyMapSubsystem::Reveal(const FVector2D& UV, float RadiusUV)
{
	const float Cx = UV.X * Res, Cy = UV.Y * Res, R = RadiusUV * Res;
	const int32 X0 = FMath::Max(0, FMath::FloorToInt(Cx - R - 1)), X1 = FMath::Min(Res - 1, FMath::CeilToInt(Cx + R + 1));
	const int32 Y0 = FMath::Max(0, FMath::FloorToInt(Cy - R - 1)), Y1 = FMath::Min(Res - 1, FMath::CeilToInt(Cy + R + 1));
	for (int32 y = Y0; y <= Y1; ++y)
	{
		for (int32 x = X0; x <= X1; ++x)
		{
			const float D = FMath::Sqrt(FMath::Square(x + 0.5f - Cx) + FMath::Square(y + 0.5f - Cy));
			const float V = FMath::Clamp((R - D) / FMath::Max(R * 0.25f, 1.f), 0.f, 1.f);
			const uint8 B = uint8(V * 255.f);
			uint8& Cell = Fog[y * Res + x];
			if (B > Cell)
			{
				if (Cell < 128 && B >= 128)
				{
					++Revealed;
				}
				Cell = B;
				bDirty = true;
			}
		}
	}
}

void UAyMapSubsystem::RevealAll()
{
	for (uint8& C : Fog)
	{
		C = 255;
	}
	Revealed = Res * Res;
	for (int32 i = 0; i < Found.Num(); ++i)
	{
		Found[i] = true;
	}
	bDirty = true;
}

float UAyMapSubsystem::GetExploredFraction() const
{
	return float(Revealed) / float(FMath::Max(Res * Res, 1));
}

void UAyMapSubsystem::PushFog()
{
	if (!FogTexture || !FogTexture->GetResource())
	{
		return;
	}
	bDirty = false;
	uint8* Copy = new uint8[Fog.Num()];
	FMemory::Memcpy(Copy, Fog.GetData(), Fog.Num());
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Res, Res);
	FogTexture->UpdateTextureRegions(0, 1, Region, Res, 1, Copy, [](uint8* SrcData, const FUpdateTextureRegion2D* Regions)
	{
		delete[] SrcData;
		delete Regions;
	});
}

void UAyMapSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Data)
	{
		return;
	}
	Timer -= DeltaTime;
	if (Timer > 0.f)
	{
		return;
	}
	Timer = 0.2f;
	AAyWorldCharacter* Char = Cast<AAyWorldCharacter>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0));
	if (!Char)
	{
		return;
	}
	const FVector Loc = Char->GetActorLocation();
	const FVector2D Size = Data->WorldMax - Data->WorldMin;
	Reveal(WorldToUV(Loc), Data->RevealRadius / FMath::Max(Size.X, 1.f));
	for (int32 i = 0; i < Data->Regions.Num(); ++i)
	{
		const FAyMapRegion& R = Data->Regions[i];
		if (!Found[i] && FVector2D::Distance(FVector2D(Loc.X, Loc.Y), R.Center) < R.Radius)
		{
			Found[i] = true;
			Char->ShowNotice(FText::Format(NSLOCTEXT("AyWorld", "RegionFound", "{0}"), R.Name), 5.f);
		}
	}
	if (bDirty)
	{
		PushFog();
	}
}

namespace
{
	const FLinearColor Ivory(0.902f, 0.874f, 0.820f, 1.f);
	const FLinearColor Turquoise(0.247f, 0.663f, 0.647f, 1.f);
	const FLinearColor Gold(0.807f, 0.539f, 0.195f, 1.f);

	void DrawLabel(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FString& Str, const FSlateFontInfo& Font, const FVector2D& Center, const FLinearColor& Color)
	{
		const FVector2D TS = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Str, Font);
		const FVector2D Pos = Center - TS * 0.5f;
		FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(TS, FSlateLayoutTransform(Pos + FVector2D(1.5f, 1.5f))), Str, Font, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, Color.A * 0.7f));
		FSlateDrawElement::MakeText(Out, Layer + 1, Geo.ToPaintGeometry(TS, FSlateLayoutTransform(Pos)), Str, Font, ESlateDrawEffect::None, Color);
	}

	TArray<FVector2D> Circle(const FVector2D& C, float R, int32 N = 40)
	{
		TArray<FVector2D> P;
		for (int32 i = 0; i <= N; ++i)
		{
			const float A = 2.f * UE_PI * i / N;
			P.Add(C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R);
		}
		return P;
	}
}

void UAyWorldMapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	SetVisibility(ESlateVisibility::Visible);
	LoadedLabelFont = LabelFont.LoadSynchronous();
	LoadedSmallFont = SmallFont.LoadSynchronous();
	const UAyMapSubsystem* Sub = UAyMapSubsystem::Get(GetWorld());
	const UAyWorldMapData* Data = Sub ? Sub->GetData() : nullptr;
	if (Data && Data->MapMaterial)
	{
		MapMID = UMaterialInstanceDynamic::Create(Data->MapMaterial, this);
		MapMID->SetTextureParameterValue(TEXT("MapTex"), Data->MapTexture);
		MapMID->SetTextureParameterValue(TEXT("FogTex"), Sub->GetFogTexture());
		MapMID->SetScalarParameterValue(TEXT("Circle"), 0.f);
	}
	ViewSpan = 1.f;
	ViewCenter = FVector2D(0.5f, 0.5f);
	OpenTime = 0.f;
	RefreshLegend();
	if (UTextBlock* T = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Txt_Hint"))))
	{
		T->SetText(FText::FromString(TEXT("Clic sur une région : voyager à cheval   ·   Molette : zoom   ·   Glisser : déplacer   ·   M : fermer")));
	}
	SetKeyboardFocus();
}

FVector2D UAyWorldMapWidget::UVToAbsolute(const FVector2D& UV) const
{
	const FGeometry& Geo = GetCachedGeometry();
	FVector2D Pos;
	float Side;
	MapRect(Geo.GetLocalSize(), Pos, Side);
	return Geo.LocalToAbsolute(UVToScreen(UV, Pos, Side));
}

int32 UAyWorldMapWidget::RegionAt(const FGeometry& Geo, const FVector2D& Local) const
{
	const UAyMapSubsystem* Sub = UAyMapSubsystem::Get(GetWorld());
	const UAyWorldMapData* Data = Sub ? Sub->GetData() : nullptr;
	if (!Data)
	{
		return -1;
	}
	FVector2D Pos;
	float Side;
	MapRect(Geo.GetLocalSize(), Pos, Side);
	if (Local.X < Pos.X || Local.Y < Pos.Y || Local.X > Pos.X + Side || Local.Y > Pos.Y + Side)
	{
		return -1;
	}
	const float Scale = FMath::Clamp(Geo.GetLocalSize().Y / 1440.f, 0.5f, 2.f);
	int32 Best = -1;
	float BestD = TNumericLimits<float>::Max();
	for (int32 i = 0; i < Data->Regions.Num(); ++i)
	{
		const FAyMapRegion& R = Data->Regions[i];
		if (R.bLandmark)
		{
			continue;
		}
		const FVector2D C = UVToScreen(Sub->WorldToUV(FVector(R.Center.X, R.Center.Y, 0.f)), Pos, Side);
		const float Rr = FMath::Max(R.Radius / FMath::Max(Data->WorldMax.X - Data->WorldMin.X, 1.f) / ViewSpan * Side * 0.7f, 40.f * Scale);
		const float D = FVector2D::Distance(C, Local);
		if (D < Rr && D / Rr < BestD)
		{
			BestD = D / Rr;
			Best = i;
		}
	}
	return Best;
}

void UAyWorldMapWidget::TravelToRegion(int32 Index)
{
	const UAyMapSubsystem* Sub = UAyMapSubsystem::Get(GetWorld());
	const UAyWorldMapData* Data = Sub ? Sub->GetData() : nullptr;
	APlayerController* PC = GetOwningPlayer();
	AAyWorldCharacter* Char = PC ? Cast<AAyWorldCharacter>(PC->GetPawn()) : nullptr;
	if (!Data || !Char || !Data->Regions.IsValidIndex(Index))
	{
		return;
	}
	const FAyMapRegion& R = Data->Regions[Index];
	const bool bOk = R.TravelPoint.IsNearlyZero() ? Char->TravelTo(R.Center, R.Radius * 0.5f) : Char->TravelToPoint(R.TravelPoint, R.TravelYaw);
	UE_LOG(LogAyWorld, Log, TEXT("Carte : voyage vers %s : %s"), *R.Name.ToString(), bOk ? TEXT("OK") : TEXT("aucun point praticable"));
	if (bOk)
	{
		OnCloseRequested.Broadcast();
	}
}

void UAyWorldMapWidget::RefreshLegend()
{
	const UAyMapSubsystem* Sub = UAyMapSubsystem::Get(GetWorld());
	const UAyWorldMapData* Data = Sub ? Sub->GetData() : nullptr;
	if (!Data || !WidgetTree)
	{
		return;
	}
	FString Lines;
	int32 FoundCount = 0;
	for (int32 i = 0; i < Data->Regions.Num(); ++i)
	{
		const FAyMapRegion& R = Data->Regions[i];
		const bool bFound = Sub->IsRegionFound(i);
		FoundCount += bFound ? 1 : 0;
		Lines += FString::Printf(TEXT("%s  %s\n"), bFound ? TEXT("◆") : TEXT("◇"), *R.Name.ToString());
		Lines += FString::Printf(TEXT("      %s\n\n"), bFound ? *R.Resources.ToString() : TEXT("Inexploré"));
	}
	if (UTextBlock* T = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Txt_Regions"))))
	{
		T->SetText(FText::FromString(Lines));
	}
	if (UTextBlock* T = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("Txt_Explored"))))
	{
		T->SetText(FText::FromString(FString::Printf(TEXT("Régions découvertes : %d / %d   ·   Carte explorée : %d %%"),
			FoundCount, Data->Regions.Num(), FMath::RoundToInt(Sub->GetExploredFraction() * 100.f))));
	}
}

void UAyWorldMapWidget::MapRect(const FVector2D& Size, FVector2D& OutPos, float& OutSide) const
{
	OutSide = FMath::Min(Size.Y * 0.84f, Size.X * 0.62f);
	OutPos = FVector2D(Size.X * 0.06f, (Size.Y - OutSide) * 0.5f);
}

FVector2D UAyWorldMapWidget::UVToScreen(const FVector2D& UV, const FVector2D& Pos, float Side) const
{
	return Pos + ((UV - ViewCenter) / ViewSpan + FVector2D(0.5f, 0.5f)) * Side;
}

void UAyWorldMapWidget::ClampView()
{
	ViewSpan = FMath::Clamp(ViewSpan, 0.12f, 1.f);
	const float H = ViewSpan * 0.5f;
	ViewCenter.X = FMath::Clamp(ViewCenter.X, H, 1.f - H);
	ViewCenter.Y = FMath::Clamp(ViewCenter.Y, H, 1.f - H);
}

void UAyWorldMapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	OpenTime += InDeltaTime;
	SetRenderOpacity(FMath::Clamp(OpenTime / 0.3f, 0.f, 1.f));
	const FVector2D Pan = PanInput + StickPan;
	if (!Pan.IsNearlyZero() || !FMath::IsNearlyZero(ZoomInput))
	{
		ViewCenter += Pan * ViewSpan * 0.9f * InDeltaTime;
		ViewSpan *= FMath::Exp(-ZoomInput * 1.6f * InDeltaTime);
		ClampView();
	}
	LegendTimer -= InDeltaTime;
	if (LegendTimer <= 0.f)
	{
		LegendTimer = 1.f;
		RefreshLegend();
	}
	if (!HasKeyboardFocus() && !HasFocusedDescendants())
	{
		SetKeyboardFocus();
	}
}

int32 UAyWorldMapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const float Scale = FMath::Clamp(Size.Y / 1440.f, 0.5f, 2.f);
	FVector2D Pos;
	float Side;
	MapRect(Size, Pos, Side);

	static const FSlateBrush White = *FCoreStyle::Get().GetBrush("WhiteBrush");
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), &White, ESlateDrawEffect::None, FLinearColor(0.012f, 0.018f, 0.024f, 0.86f));

	const UAyMapSubsystem* Sub = UAyMapSubsystem::Get(GetWorld());
	const UAyWorldMapData* Data = Sub ? Sub->GetData() : nullptr;
	if (MapMID && Data)
	{
		MapMID->SetVectorParameterValue(TEXT("Center"), FLinearColor(ViewCenter.X, ViewCenter.Y, 0.f, 0.f));
		MapMID->SetScalarParameterValue(TEXT("Span"), ViewSpan);
		FSlateBrush MapBrush;
		MapBrush.SetResourceObject(MapMID);
		MapBrush.ImageSize = FVector2D(Side);
		MapBrush.DrawAs = ESlateBrushDrawType::Image;
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(FVector2D(Side), FSlateLayoutTransform(Pos)), &MapBrush, ESlateDrawEffect::None, FLinearColor::White);
	}
	const FPaintGeometry PG = AllottedGeometry.ToPaintGeometry();
	{
		TArray<FVector2D> Frame = { Pos, Pos + FVector2D(Side, 0.f), Pos + FVector2D(Side, Side), Pos + FVector2D(0.f, Side), Pos };
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 2, PG, Frame, ESlateDrawEffect::None, Ivory.CopyWithNewOpacity(0.55f), true, 1.5f);
	}
	if (!Data)
	{
		return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 3, InWidgetStyle, bParentEnabled);
	}
	const FSlateRect Clip(Pos, Pos + FVector2D(Side));
	OutDrawElements.PushClip(FSlateClippingZone(AllottedGeometry.GetLayoutBoundingRect(Clip)));

	const FSlateFontInfo LabelInfo = LoadedLabelFont ? FSlateFontInfo(LoadedLabelFont, FMath::RoundToInt(26.f * Scale)) : FCoreStyle::GetDefaultFontStyle("Regular", FMath::RoundToInt(24.f * Scale));
	const FSlateFontInfo SmallInfo = LoadedSmallFont ? FSlateFontInfo(LoadedSmallFont, FMath::RoundToInt(15.f * Scale)) : FCoreStyle::GetDefaultFontStyle("Regular", FMath::RoundToInt(14.f * Scale));
	for (int32 i = 0; i < Data->Regions.Num(); ++i)
	{
		const FAyMapRegion& R = Data->Regions[i];
		const FVector2D C = UVToScreen(Sub->WorldToUV(FVector(R.Center.X, R.Center.Y, 0.f)), Pos, Side);
		const bool bFound = Sub->IsRegionFound(i);
		if (R.bLandmark)
		{
			if (bFound)
			{
				DrawLabel(OutDrawElements, LayerId + 6, AllottedGeometry, R.Name.ToString(), SmallInfo, C, Ivory.CopyWithNewOpacity(0.8f));
			}
			continue;
		}
		if (i == HoverRegion)
		{
			const float Rr = FMath::Max(R.Radius / FMath::Max(Data->WorldMax.X - Data->WorldMin.X, 1.f) / ViewSpan * Side * 0.7f, 40.f * Scale);
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 5, PG, Circle(C, Rr, 64), ESlateDrawEffect::None, Gold.CopyWithNewOpacity(0.95f), true, 2.5f);
			DrawLabel(OutDrawElements, LayerId + 6, AllottedGeometry, TEXT("Voyager ici"), SmallInfo, C - FVector2D(0.f, 30.f * Scale), Gold);
		}
		if (bFound)
		{
			DrawLabel(OutDrawElements, LayerId + 6, AllottedGeometry, R.Name.ToString(), LabelInfo, C, Ivory.CopyWithNewOpacity(0.95f));
		}
		else
		{
			const float Rr = R.Radius / FMath::Max(Data->WorldMax.X - Data->WorldMin.X, 1.f) / ViewSpan * Side;
			const TArray<FVector2D> Ring = Circle(C, Rr, 48);
			for (int32 k = 0; k + 1 < Ring.Num(); k += 2)
			{
				FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 5, PG, { Ring[k], Ring[k + 1] }, ESlateDrawEffect::None, Gold.CopyWithNewOpacity(0.7f), true, 1.5f);
			}
			DrawLabel(OutDrawElements, LayerId + 6, AllottedGeometry, TEXT("?"), LabelInfo, C, Gold.CopyWithNewOpacity(0.9f));
			DrawLabel(OutDrawElements, LayerId + 6, AllottedGeometry, R.Name.ToString(), SmallInfo, C + FVector2D(0.f, 26.f * Scale), Ivory.CopyWithNewOpacity(0.55f));
		}
	}

	const APlayerController* PC = GetOwningPlayer();
	const AAyWorldCharacter* Char = PC ? Cast<AAyWorldCharacter>(PC->GetPawn()) : nullptr;
	if (Char)
	{
		if (const AAyHorse* Horse = Char->GetOwnedHorse(); Horse && !Char->IsMounted())
		{
			const FVector2D H = UVToScreen(Sub->WorldToUV(Horse->GetActorLocation()), Pos, Side);
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 7, PG, Circle(H, 7.f * Scale, 24), ESlateDrawEffect::None, Gold, true, 2.f);
			DrawLabel(OutDrawElements, LayerId + 7, AllottedGeometry, Horse->DisplayName.ToString(), SmallInfo, H + FVector2D(0.f, 18.f * Scale), Gold);
		}
		const FVector2D P = UVToScreen(Sub->WorldToUV(Char->GetActorLocation()), Pos, Side);
		const float Ang = FMath::DegreesToRadians(PC->GetControlRotation().Yaw);
		const FVector2D F(FMath::Sin(Ang), -FMath::Cos(Ang));
		const FVector2D Rt(-F.Y, F.X);
		const float L = 13.f * Scale;
		TArray<FVector2D> Arrow = { P + F * L, P - F * L * 0.6f + Rt * L * 0.65f, P - F * L * 0.25f, P - F * L * 0.6f - Rt * L * 0.65f, P + F * L };
		TArray<FVector2D> Shadow;
		for (const FVector2D& A : Arrow) { Shadow.Add(A + FVector2D(1.5f, 1.5f)); }
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 8, PG, Shadow, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.6f), true, 3.f);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 9, PG, Arrow, ESlateDrawEffect::None, Turquoise, true, 3.f);
	}
	OutDrawElements.PopClip();

	{
		const FVector2D N = Pos + FVector2D(Side - 34.f * Scale, 44.f * Scale);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 10, PG, { N + FVector2D(0.f, 18.f * Scale), N - FVector2D(0.f, 14.f * Scale) }, ESlateDrawEffect::None, Ivory, true, 1.5f);
		DrawLabel(OutDrawElements, LayerId + 10, AllottedGeometry, TEXT("N"), SmallInfo, N - FVector2D(0.f, 26.f * Scale), Ivory);
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 12, InWidgetStyle, bParentEnabled);
}

FReply UAyWorldMapWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::M || K == EKeys::Escape || K == EKeys::Tab || K == EKeys::Gamepad_FaceButton_Right || K == EKeys::Gamepad_Special_Left)
	{
		if (OpenTime > 0.15f)
		{
			OnCloseRequested.Broadcast();
		}
		return FReply::Handled();
	}
	if (K == EKeys::W || K == EKeys::Z || K == EKeys::Up) { PanInput.Y = -1.f; return FReply::Handled(); }
	if (K == EKeys::S || K == EKeys::Down) { PanInput.Y = 1.f; return FReply::Handled(); }
	if (K == EKeys::A || K == EKeys::Q || K == EKeys::Left) { PanInput.X = -1.f; return FReply::Handled(); }
	if (K == EKeys::D || K == EKeys::Right) { PanInput.X = 1.f; return FReply::Handled(); }
	if (K == EKeys::Add || K == EKeys::E || K == EKeys::Gamepad_RightTrigger) { ZoomInput = 1.f; return FReply::Handled(); }
	if (K == EKeys::Subtract || K == EKeys::Gamepad_LeftTrigger) { ZoomInput = -1.f; return FReply::Handled(); }
	if (K == EKeys::Gamepad_LeftShoulder || K == EKeys::Gamepad_RightShoulder || K == EKeys::PageUp || K == EKeys::PageDown)
	{
		const UAyMapSubsystem* Sub = UAyMapSubsystem::Get(GetWorld());
		const UAyWorldMapData* Data = Sub ? Sub->GetData() : nullptr;
		if (Data && Data->Regions.Num() > 0)
		{
			const int32 Step = (K == EKeys::Gamepad_LeftShoulder || K == EKeys::PageUp) ? -1 : 1;
			HoverRegion = (FMath::Max(HoverRegion, Step > 0 ? -1 : 0) + Step + Data->Regions.Num()) % Data->Regions.Num();
			const FAyMapRegion& R = Data->Regions[HoverRegion];
			ViewCenter = Sub->WorldToUV(FVector(R.Center.X, R.Center.Y, 0.f));
			ViewSpan = FMath::Min(ViewSpan, 0.5f);
			ClampView();
		}
		return FReply::Handled();
	}
	if ((K == EKeys::Enter || K == EKeys::Gamepad_FaceButton_Left) && HoverRegion >= 0)
	{
		TravelToRegion(HoverRegion);
		return FReply::Handled();
	}
	if (K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Bottom)
	{
		const APlayerController* PC = GetOwningPlayer();
		if (const UAyMapSubsystem* Sub = UAyMapSubsystem::Get(GetWorld()); Sub && PC && PC->GetPawn())
		{
			ViewCenter = Sub->WorldToUV(PC->GetPawn()->GetActorLocation());
			ViewSpan = FMath::Min(ViewSpan, 0.4f);
			ClampView();
		}
		return FReply::Handled();
	}
	return FReply::Handled();
}

FReply UAyWorldMapWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::W || K == EKeys::Z || K == EKeys::Up || K == EKeys::S || K == EKeys::Down) { PanInput.Y = 0.f; }
	if (K == EKeys::A || K == EKeys::Q || K == EKeys::Left || K == EKeys::D || K == EKeys::Right) { PanInput.X = 0.f; }
	if (K == EKeys::Add || K == EKeys::E || K == EKeys::Subtract || K == EKeys::Gamepad_RightTrigger || K == EKeys::Gamepad_LeftTrigger) { ZoomInput = 0.f; }
	return FReply::Handled();
}

FReply UAyWorldMapWidget::NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent)
{
	const FKey K = InAnalogEvent.GetKey();
	const float V = FMath::Abs(InAnalogEvent.GetAnalogValue()) > 0.2f ? InAnalogEvent.GetAnalogValue() : 0.f;
	if (K == EKeys::Gamepad_LeftX) { StickPan.X = V; }
	else if (K == EKeys::Gamepad_LeftY) { StickPan.Y = -V; }
	else if (K == EKeys::Gamepad_RightTriggerAxis) { ZoomInput = V; }
	else if (K == EKeys::Gamepad_LeftTriggerAxis) { ZoomInput = -V; }
	return FReply::Handled();
}

FReply UAyWorldMapWidget::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	FVector2D Pos;
	float Side;
	MapRect(InGeometry.GetLocalSize(), Pos, Side);
	const FVector2D Local = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
	const FVector2D Before = ViewCenter + ((Local - Pos) / Side - FVector2D(0.5f, 0.5f)) * ViewSpan;
	ViewSpan *= InMouseEvent.GetWheelDelta() > 0.f ? 0.8f : 1.25f;
	ClampView();
	const FVector2D After = ViewCenter + ((Local - Pos) / Side - FVector2D(0.5f, 0.5f)) * ViewSpan;
	ViewCenter += Before - After;
	ClampView();
	return FReply::Handled();
}

FReply UAyWorldMapWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UE_LOG(LogAyWorld, Log, TEXT("Carte : clic %s"), *InMouseEvent.GetEffectingButton().ToString());
	bDragging = true;
	DragDistance = 0.f;
	DragLast = InMouseEvent.GetScreenSpacePosition();
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UAyWorldMapWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	bDragging = false;
	UE_LOG(LogAyWorld, Log, TEXT("Carte : relâché %s, glissé %.1f px, région %d"), *InMouseEvent.GetEffectingButton().ToString(), DragDistance,
		RegionAt(InGeometry, InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition())));
	if (DragDistance < 6.f && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		const int32 Region = RegionAt(InGeometry, InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()));
		if (Region >= 0)
		{
			TravelToRegion(Region);
		}
	}
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UAyWorldMapWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bDragging)
	{
		FVector2D Pos;
		float Side;
		MapRect(InGeometry.GetLocalSize(), Pos, Side);
		const FVector2D Now = InMouseEvent.GetScreenSpacePosition();
		const FVector2D DeltaLocal = InGeometry.AbsoluteToLocal(Now) - InGeometry.AbsoluteToLocal(DragLast);
		DragLast = Now;
		DragDistance += DeltaLocal.Size();
		ViewCenter -= DeltaLocal / Side * ViewSpan;
		ClampView();
		return FReply::Handled();
	}
	HoverRegion = RegionAt(InGeometry, InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()));
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}
