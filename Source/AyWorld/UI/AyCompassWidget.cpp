#include "UI/AyCompassWidget.h"

#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "AyWorldCharacter.h"
#include "Survival/AySurvivalComponent.h"
#include "Inventory/AyInventoryComponent.h"
#include "UI/AyWorldMap.h"
#include "Riding/AyHorse.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{

	float GaugeAlpha(const UAySurvivalComponent& Surv, EAyVital Vital, float Now, float HideDelay, float RestOpacity)
	{
		const float Active = !Surv.IsFull(Vital)
			? FMath::Clamp((Now - Surv.GetNotFullSince(Vital)) / 0.4f, 0.f, 1.f)
			: 1.f - FMath::Clamp((Now - Surv.GetFullSince(Vital) - HideDelay) / 0.4f, 0.f, 1.f);
		return FMath::Lerp(RestOpacity, 1.f, Active);
	}

	TArray<FVector2D> RectPoints(const FVector2D& Min, const FVector2D& Size)
	{
		return { Min, Min + FVector2D(Size.X, 0.f), Min + Size, Min + FVector2D(0.f, Size.Y), Min };
	}
}

FSlateBrush UAyCompassWidget::MakeBrush(UTexture2D* Texture)
{
	FSlateBrush Brush;
	if (Texture)
	{
		LoadedAssets.Add(Texture);
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
		Brush.DrawAs = ESlateBrushDrawType::Image;
	}
	return Brush;
}

void UAyCompassWidget::NativeConstruct()
{
	Super::NativeConstruct();
	StrokeBrush = MakeBrush(BarStrokeTexture.LoadSynchronous());
	HeartBrush = MakeBrush(HeartIcon.LoadSynchronous());
	WheatBrush = MakeBrush(WheatIcon.LoadSynchronous());
	RunBrush = MakeBrush(RunIcon.LoadSynchronous());
	LoadedFont = TextFont.LoadSynchronous();
	DiscBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
}

void UAyCompassWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const APlayerController* PC = GetOwningPlayer();
	const AAyWorldCharacter* Char = PC ? Cast<AAyWorldCharacter>(PC->GetPawn()) : nullptr;
	if (!MinimapMID)
	{
		if (const UAyMapSubsystem* Sub = UAyMapSubsystem::Get(GetWorld()); Sub && Sub->GetData() && Sub->GetData()->MapMaterial)
		{
			MinimapMID = UMaterialInstanceDynamic::Create(Sub->GetData()->MapMaterial, this);
			MinimapMID->SetTextureParameterValue(TEXT("MapTex"), Sub->GetData()->MapTexture);
			MinimapMID->SetTextureParameterValue(TEXT("FogTex"), Sub->GetFogTexture());
			MinimapMID->SetScalarParameterValue(TEXT("Circle"), 1.f);
		}
	}
	if (MinimapMID && Char)
	{
		if (const UAyMapSubsystem* Sub = UAyMapSubsystem::Get(GetWorld()); Sub && Sub->GetData())
		{
			const UAyWorldMapData* Data = Sub->GetData();
			const AAyHorse* Horse = Char->GetMountedHorse();
			const float SpeedA = Horse ? FMath::Clamp(Horse->GetSpeed() / FMath::Max(Horse->FullGallopSpeed, 1.f), 0.f, 1.f) : 0.f;
			const float Want = Horse ? FMath::Lerp(Data->MinimapSpan.X * 1.3f, Data->MinimapSpan.Y, SpeedA) : Data->MinimapSpan.X;
			MinimapSpanNow = FMath::FInterpTo(MinimapSpanNow, Want, InDeltaTime, 1.5f);
			const FVector2D UV = Sub->WorldToUV(Char->GetActorLocation());
			MinimapMID->SetVectorParameterValue(TEXT("Center"), FLinearColor(UV.X, UV.Y, 0.f, 0.f));
			MinimapMID->SetScalarParameterValue(TEXT("Span"), MinimapSpanNow / FMath::Max(Data->WorldMax.X - Data->WorldMin.X, 1.f));
		}
	}
	if (const UAyInventoryComponent* Inv = Char ? Char->GetInventoryComponent() : nullptr)
	{
		for (const FAyItemDef& Def : Inv->ItemDefs)
		{
			if (!ItemBrushes.Contains(Def.Id))
			{
				ItemBrushes.Add(Def.Id, MakeBrush(Def.Icon.LoadSynchronous()));
			}
		}
	}
}

FSlateFontInfo UAyCompassWidget::MakeFont(float Size) const
{
	const int32 Px = FMath::Max(1, FMath::RoundToInt(Size));
	return LoadedFont ? FSlateFontInfo(LoadedFont, Px) : FCoreStyle::GetDefaultFontStyle("Regular", Px);
}

void UAyCompassWidget::PaintText(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const FString& Str, const FSlateFontInfo& Font, const FVector2D& Pos, const FLinearColor& Color) const
{
	const FVector2D TS = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Str, Font);
	FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(TS, FSlateLayoutTransform(Pos + FVector2D(1.f, 1.f))), Str, Font, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, Color.A * 0.6f));
	FSlateDrawElement::MakeText(Out, Layer + 1, Geo.ToPaintGeometry(TS, FSlateLayoutTransform(Pos)), Str, Font, ESlateDrawEffect::None, Color);
}

void UAyCompassWidget::PaintBar(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const FVector2D& Pos, const FVector2D& BarSize, float Fraction, const FLinearColor& Fill, float Alpha) const
{
	if (!StrokeBrush.GetResourceObject())
	{
		return;
	}
	FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(BarSize, FSlateLayoutTransform(Pos)), &StrokeBrush, ESlateDrawEffect::None, FLinearColor(0.02f, 0.025f, 0.03f, 0.55f * Alpha));
	if (Fraction > 0.f)
	{
		FSlateBrush Part = StrokeBrush;
		Part.SetUVRegion(FBox2f(FVector2f(0.f, 0.f), FVector2f(Fraction, 1.f)));
		FSlateDrawElement::MakeBox(Out, Layer + 1, Geo.ToPaintGeometry(FVector2D(BarSize.X * Fraction, BarSize.Y), FSlateLayoutTransform(Pos)), &Part, ESlateDrawEffect::None, Fill.CopyWithNewOpacity(Fill.A * Alpha));
	}
}

void UAyCompassWidget::PaintVitals(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const UAySurvivalComponent& Surv, float Scale, float Now) const
{
	const FVector2D Size = Geo.GetLocalSize();
	const float Left = 96.f * Scale;
	const float IconSize = 26.f * Scale;
	const float DiscSize = 44.f * Scale;
	const FVector2D BarSize(360.f * Scale, 14.f * Scale);
	const float BarX = Left + DiscSize + 14.f * Scale;

	struct FRow { EAyVital Vital; const FSlateBrush* Icon; FLinearColor Color; float CenterY; };
	const FRow Rows[3] = {
		{ EAyVital::Health, &HeartBrush, HealthColor, Size.Y - 210.f * Scale },
		{ EAyVital::Hunger, &WheatBrush, HungerColor, Size.Y - 158.f * Scale },
		{ EAyVital::Stamina, &RunBrush, StaminaColor, Size.Y - 106.f * Scale },
	};
	for (const FRow& Row : Rows)
	{
		const float Alpha = GaugeAlpha(Surv, Row.Vital, Now, Surv.GaugeHideDelay, GaugeRestOpacity);
		if (Alpha <= 0.f)
		{
			continue;
		}
		const float Fraction = Surv.GetFraction(Row.Vital);
		FLinearColor Fill = Row.Color;
		if (Row.Vital == EAyVital::Health && Fraction < 0.25f)
		{
			Fill.A *= 0.65f + 0.35f * FMath::Sin(Now * 2.f * UE_PI / 1.5f);
		}
		if (Row.Vital == EAyVital::Stamina && !Surv.CanSprint())
		{
			Fill.A *= 0.45f;
		}
		const FVector2D DiscPos(Left, Row.CenterY - DiscSize * 0.5f);
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(FVector2D(DiscSize), FSlateLayoutTransform(DiscPos)), &DiscBrush, ESlateDrawEffect::None, SmokeColor.CopyWithNewOpacity(0.7f * Alpha));
		if (Row.Icon->GetResourceObject())
		{
			const FVector2D IconPos = DiscPos + FVector2D((DiscSize - IconSize) * 0.5f);
			FSlateDrawElement::MakeBox(Out, Layer + 1, Geo.ToPaintGeometry(FVector2D(IconSize), FSlateLayoutTransform(IconPos)), Row.Icon, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.95f * Alpha));
		}
		PaintBar(Geo, Out, Layer, FVector2D(BarX, Row.CenterY - BarSize.Y * 0.5f), BarSize, Fraction, Fill, Alpha);
	}
}

void UAyCompassWidget::PaintHotbar(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const UAyInventoryComponent& Inv, float Scale, float Now) const
{
	const FVector2D Size = Geo.GetLocalSize();
	const TArray<FAyItemStack>& Slots = Inv.GetSlots();
	const int32 N = FMath::Min(Slots.Num(), Inv.HotbarSize);
	const float SlotSize = 80.f * Scale;
	const float Gap = 10.f * Scale;
	const float TotalW = N > 0 ? N * SlotSize + (N - 1) * Gap : 320.f * Scale;
	const float CenterX = Size.X * 0.5f;
	const float X0 = CenterX - TotalW * 0.5f;
	const float Y0 = Size.Y - 72.f * Scale - SlotSize;
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");

	if (N == 0)
	{
		return;
	}
	const float Since = Now - Inv.GetLastChangeTime();
	const float HotAlpha = FMath::Lerp(HotbarRestOpacity, 1.f, 1.f - FMath::Clamp((Since - 2.f) / 0.5f, 0.f, 1.f));
	const FSlateFontInfo CountFont = MakeFont(15.f * Scale);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	for (int32 i = 0; i < N; ++i)
	{
		const FVector2D Min(X0 + i * (SlotSize + Gap), Y0);
		const FVector2D Box(SlotSize, SlotSize);
		const bool bActive = i == Inv.GetActiveSlot();
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(Box, FSlateLayoutTransform(Min)), White, ESlateDrawEffect::None, SmokeColor.CopyWithNewOpacity(SmokeColor.A * HotAlpha));
		FSlateDrawElement::MakeLines(Out, Layer + 1, Geo.ToPaintGeometry(), RectPoints(Min, Box), ESlateDrawEffect::None,
			bActive ? AccentColor.CopyWithNewOpacity(HotAlpha) : LineColor.CopyWithNewOpacity(0.32f * HotAlpha), true, bActive ? 2.f : 1.f);

		const FAyItemStack& Stack = Slots[i];
		if (Stack.IsEmpty())
		{
			continue;
		}
		if (const FSlateBrush* Icon = ItemBrushes.Find(Stack.ItemId); Icon && Icon->GetResourceObject())
		{
			const float Inset = 10.f * Scale;
			FSlateDrawElement::MakeBox(Out, Layer + 2, Geo.ToPaintGeometry(Box - FVector2D(2.f * Inset), FSlateLayoutTransform(Min + FVector2D(Inset))), Icon, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, HotAlpha));
		}
		else if (const FAyItemDef* Def = Inv.FindDef(Stack.ItemId))
		{
			const FSlateFontInfo SmallFont = MakeFont(13.f * Scale);
			const FString Short = Def->DisplayName.ToString().Left(9);
			const FVector2D SS = Measure->Measure(Short, SmallFont);
			PaintText(Geo, Out, Layer + 2, Short, SmallFont, Min + (Box - SS) * 0.5f, LineColor.CopyWithNewOpacity(0.85f * HotAlpha));
		}
		if (Stack.Count > 1)
		{
			const FString Count = FString::FromInt(Stack.Count);
			const FVector2D CS = Measure->Measure(Count, CountFont);
			PaintText(Geo, Out, Layer + 3, Count, CountFont, Min + Box - CS - FVector2D(6.f, 3.f) * Scale, LineColor.CopyWithNewOpacity(0.95f * HotAlpha));
		}
	}

	if (const FAyItemDef* Def = Inv.FindDef(Inv.GetActiveItem()))
	{
		const float A = 1.f - FMath::Clamp((Since - 2.f) / 0.5f, 0.f, 1.f);
		if (A > 0.f)
		{
			const FSlateFontInfo NameFont = MakeFont(19.f * Scale);
			const FString Name = Def->DisplayName.ToString();
			const FVector2D NS = Measure->Measure(Name, NameFont);
			PaintText(Geo, Out, Layer + 3, Name, NameFont, FVector2D(CenterX - NS.X * 0.5f, Y0 + SlotSize + 12.f * Scale), LineColor.CopyWithNewOpacity(0.92f * A));
		}
	}
}

void UAyCompassWidget::PaintGainToast(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const UAyInventoryComponent& Inv, float Scale, float Now) const
{
	const float T = Now - Inv.GetLastGainTime();
	const FAyItemDef* Def = Inv.FindDef(Inv.GetLastGainItem());
	if (T >= 2.5f || !Def || Inv.GetLastGainCount() <= 0)
	{
		return;
	}
	const FVector2D Size = Geo.GetLocalSize();
	const float A = FMath::Clamp((2.5f - T) / 0.8f, 0.f, 1.f) * FMath::Clamp(T / 0.15f, 0.f, 1.f);
	const FSlateFontInfo Font = MakeFont(20.f * Scale);
	const FString Str = FString::Printf(TEXT("+%d %s"), Inv.GetLastGainCount(), *Def->DisplayName.ToString());
	const FVector2D TS = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Str, Font);
	const float IconSize = 34.f * Scale;
	const float Right = Size.X - 96.f * Scale;
	const float CenterY = Size.Y - 116.f * Scale - T * 14.f * Scale;
	PaintText(Geo, Out, Layer + 1, Str, Font, FVector2D(Right - TS.X, CenterY - TS.Y * 0.5f), LineColor.CopyWithNewOpacity(0.95f * A));
	if (const FSlateBrush* Icon = ItemBrushes.Find(Def->Id); Icon && Icon->GetResourceObject())
	{
		const FVector2D IconPos(Right - TS.X - 10.f * Scale - IconSize, CenterY - IconSize * 0.5f);
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(FVector2D(IconSize), FSlateLayoutTransform(IconPos)), Icon, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, A));
	}
}

int32 UAyCompassWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const APlayerController* PC = GetOwningPlayer();
	const float Yaw = PC ? PC->GetControlRotation().Yaw : 0.f;

	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const float Scale = FMath::Clamp(Size.Y / 1440.f, 0.5f, 2.f);
	const float Width = BandWidth * Scale;
	const float CenterX = Size.X * 0.5f;
	const float Y = TopMargin * Scale;
	const float PxPerDeg = Width / VisibleDegrees;
	const float HalfDeg = VisibleDegrees * 0.5f;

	const FLinearColor Line = LineColor.CopyWithNewOpacity(LineColor.A * Opacity);
	const FLinearColor Accent = AccentColor.CopyWithNewOpacity(AccentColor.A * Opacity);
	const FPaintGeometry PG = AllottedGeometry.ToPaintGeometry();

	{
		TArray<FVector2D> Pts = { FVector2D(CenterX - Width * 0.5f, Y), FVector2D(CenterX + Width * 0.5f, Y) };
		TArray<FVector2D> Shadow = { Pts[0] + FVector2D(1.f, 1.f), Pts[1] + FVector2D(1.f, 1.f) };
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PG, Shadow, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.35f), false, 1.f);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, PG, Pts, ESlateDrawEffect::None, Line, false, 1.f);
	}

	const FSlateFontInfo Font = MakeFont(FontSize * Scale);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	static const TCHAR* Cardinals[4] = { TEXT("N"), TEXT("E"), TEXT("S"), TEXT("O") };

	const int32 StartDeg = FMath::FloorToInt((Yaw - HalfDeg) / 5.f) * 5;
	const int32 EndDeg = FMath::CeilToInt((Yaw + HalfDeg) / 5.f) * 5;
	for (int32 Deg = StartDeg; Deg <= EndDeg; Deg += 5)
	{
		const float Rel = Deg - Yaw;
		if (FMath::Abs(Rel) > HalfDeg) continue;
		const float X = CenterX + Rel * PxPerDeg;
		const int32 Norm = ((Deg % 360) + 360) % 360;
		const bool bCardinal = (Norm % 90) == 0;
		const bool bMajor = (Norm % 15) == 0;
		const float Len = (bCardinal ? 14.f : bMajor ? 9.f : 5.f) * Scale;
		const float Edge = 1.f - FMath::Pow(FMath::Abs(Rel) / HalfDeg, 3.f);
		const FLinearColor C = Line.CopyWithNewOpacity(Line.A * Edge);
		TArray<FVector2D> Tick = { FVector2D(X, Y + 2.f), FVector2D(X, Y + 2.f + Len) };
		TArray<FVector2D> TickShadow = { Tick[0] + FVector2D(1.f, 1.f), Tick[1] + FVector2D(1.f, 1.f) };
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PG, TickShadow, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.35f * Edge), false, 1.f);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, PG, Tick, ESlateDrawEffect::None, C, false, 1.f);
		if (bCardinal)
		{
			const FString Label = Cardinals[Norm / 90];
			const FVector2D TextSize = Measure->Measure(Label, Font);
			PaintText(AllottedGeometry, OutDrawElements, LayerId + 2, Label, Font, FVector2D(X - TextSize.X * 0.5f, Y + 4.f + Len), C);
		}
	}

	{
		const float T = 7.f * Scale;
		TArray<FVector2D> Tri = { FVector2D(CenterX - T * 0.8f, Y - 3.f - T), FVector2D(CenterX + T * 0.8f, Y - 3.f - T), FVector2D(CenterX, Y - 3.f), FVector2D(CenterX - T * 0.8f, Y - 3.f - T) };
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 2, PG, Tri, ESlateDrawEffect::None, Accent, true, 1.5f);
	}

	const AAyWorldCharacter* Char = PC ? Cast<AAyWorldCharacter>(PC->GetPawn()) : nullptr;
	if (!Char)
	{
		return LayerId + 4;
	}
	const UWorld* W = GetWorld();
	const float Now = W ? W->GetTimeSeconds() : 0.f;

	FText Action;
	if (Char->GetInteractionPrompt(Action))
	{
		const float R = 9.f * Scale;
		const FVector2D C(CenterX, Size.Y * 0.5f);
		TArray<FVector2D> Ring;
		for (int32 i = 0; i <= 32; ++i)
		{
			const float A = 2.f * UE_PI * i / 32.f;
			Ring.Add(C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R);
		}
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 5, PG, Ring, ESlateDrawEffect::None, AccentColor.CopyWithNewOpacity(0.9f), true, 1.5f);
		const FSlateFontInfo TextFontInfo = MakeFont(19.f * Scale);
		const FString ActStr = Action.ToString();
		const FVector2D AS = Measure->Measure(ActStr, TextFontInfo);
		PaintText(AllottedGeometry, OutDrawElements, LayerId + 6, ActStr, TextFontInfo, FVector2D(CenterX - AS.X * 0.5f, C.Y + R + 14.f * Scale), LineColor.CopyWithNewOpacity(0.92f));
		FText Hint;
		if (Char->GetInteractionHint(Hint) && !Hint.IsEmpty())
		{
			const FSlateFontInfo HintFont = MakeFont(15.f * Scale);
			const FString HintStr = Hint.ToString();
			const FVector2D HS = Measure->Measure(HintStr, HintFont);
			PaintText(AllottedGeometry, OutDrawElements, LayerId + 6, HintStr, HintFont, FVector2D(CenterX - HS.X * 0.5f, C.Y + R + 14.f * Scale + AS.Y + 4.f * Scale), LineColor.CopyWithNewOpacity(0.6f));
		}
	}

	const UAySurvivalComponent* Surv = Char->GetSurvivalComponent();
	if (Surv)
	{
		PaintVitals(AllottedGeometry, OutDrawElements, LayerId + 8, *Surv, Scale, Now);
	}
	if (const UAyInventoryComponent* Inv = Char->GetInventoryComponent())
	{
		PaintHotbar(AllottedGeometry, OutDrawElements, LayerId + 12, *Inv, Scale, Now);
		PaintGainToast(AllottedGeometry, OutDrawElements, LayerId + 18, *Inv, Scale, Now);
	}
	PaintMinimap(AllottedGeometry, OutDrawElements, LayerId + 22, *Char, Scale);
	PaintNotice(AllottedGeometry, OutDrawElements, LayerId + 30, *Char, Scale);
	return LayerId + 34;
}

void UAyCompassWidget::PaintMinimap(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const AAyWorldCharacter& Char, float Scale) const
{
	const UAyMapSubsystem* Sub = UAyMapSubsystem::Get(GetWorld());
	if (!MinimapMID || !Sub || !Sub->GetData())
	{
		return;
	}
	const UAyWorldMapData* Data = Sub->GetData();
	const FVector2D Size = Geo.GetLocalSize();
	const float D = MinimapSize * Scale;
	const FVector2D Pos(Size.X - MinimapMargin * Scale - D, MinimapMargin * Scale);
	const FVector2D C = Pos + FVector2D(D * 0.5f);
	const FPaintGeometry PG = Geo.ToPaintGeometry();

	FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(FVector2D(D + 10.f * Scale), FSlateLayoutTransform(Pos - FVector2D(5.f * Scale))), &DiscBrush, ESlateDrawEffect::None, SmokeColor.CopyWithNewOpacity(0.55f));
	FSlateBrush MapBrush;
	MapBrush.SetResourceObject(MinimapMID);
	MapBrush.ImageSize = FVector2D(D);
	MapBrush.DrawAs = ESlateBrushDrawType::Image;
	FSlateDrawElement::MakeBox(Out, Layer + 1, Geo.ToPaintGeometry(FVector2D(D), FSlateLayoutTransform(Pos)), &MapBrush, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.95f));
	TArray<FVector2D> Ring;
	for (int32 i = 0; i <= 64; ++i)
	{
		const float A = 2.f * UE_PI * i / 64.f;
		Ring.Add(C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * D * 0.5f);
	}
	FSlateDrawElement::MakeLines(Out, Layer + 2, PG, Ring, ESlateDrawEffect::None, LineColor.CopyWithNewOpacity(0.75f), true, 1.5f);

	const FSlateFontInfo Font = MakeFont(14.f * Scale);
	PaintText(Geo, Out, Layer + 3, TEXT("N"), Font, C + FVector2D(-4.5f * Scale, -D * 0.5f - 20.f * Scale), LineColor.CopyWithNewOpacity(0.9f));

	const float SpanWorld = MinimapSpanNow;
	const FVector2D PlayerUV = Sub->WorldToUV(Char.GetActorLocation());
	const float WorldSize = Data->WorldMax.X - Data->WorldMin.X;
	auto ToMini = [&](const FVector& World, bool& bInside) -> FVector2D
	{
		const FVector2D Rel = (Sub->WorldToUV(World) - PlayerUV) * WorldSize / FMath::Max(SpanWorld, 1.f);
		FVector2D P = Rel * D;
		const float Max = D * 0.5f - 8.f * Scale;
		bInside = P.Size() <= Max;
		if (!bInside)
		{
			P = P.GetSafeNormal() * Max;
		}
		return C + P;
	};
	if (const AAyHorse* Horse = Char.GetOwnedHorse(); Horse && !Char.IsMounted())
	{
		bool bIn = false;
		const FVector2D H = ToMini(Horse->GetActorLocation(), bIn);
		FSlateDrawElement::MakeBox(Out, Layer + 4, Geo.ToPaintGeometry(FVector2D(10.f * Scale), FSlateLayoutTransform(H - FVector2D(5.f * Scale))), &DiscBrush, ESlateDrawEffect::None, HungerColor.CopyWithNewOpacity(bIn ? 1.f : 0.7f));
	}
	const APlayerController* PC = GetOwningPlayer();
	const float Ang = FMath::DegreesToRadians(PC ? PC->GetControlRotation().Yaw : 0.f);
	const FVector2D F(FMath::Sin(Ang), -FMath::Cos(Ang));
	const FVector2D Rt(-F.Y, F.X);
	const float L = 10.f * Scale;
	TArray<FVector2D> Arrow = { C + F * L, C - F * L * 0.6f + Rt * L * 0.65f, C - F * L * 0.25f, C - F * L * 0.6f - Rt * L * 0.65f, C + F * L };
	TArray<FVector2D> Shadow;
	for (const FVector2D& A : Arrow) { Shadow.Add(A + FVector2D(1.f, 1.f)); }
	FSlateDrawElement::MakeLines(Out, Layer + 5, PG, Shadow, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.6f), true, 2.5f);
	FSlateDrawElement::MakeLines(Out, Layer + 6, PG, Arrow, ESlateDrawEffect::None, AccentColor, true, 2.5f);
}

void UAyCompassWidget::PaintNotice(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const AAyWorldCharacter& Char, float Scale) const
{
	FText Text;
	float Alpha = 0.f;
	if (!Char.GetNotice(Text, Alpha) || Alpha <= 0.f)
	{
		return;
	}
	const FVector2D Size = Geo.GetLocalSize();
	const FSlateFontInfo Font = MakeFont(24.f * Scale);
	const FString Str = Text.ToString();
	const FVector2D TS = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Str, Font);
	const FVector2D P(Size.X * 0.5f - TS.X * 0.5f, Size.Y * 0.2f);
	const float W = FMath::Max(TS.X * 0.5f, 80.f * Scale);
	TArray<FVector2D> Rule = { FVector2D(Size.X * 0.5f - W * 0.5f, P.Y - 10.f * Scale), FVector2D(Size.X * 0.5f + W * 0.5f, P.Y - 10.f * Scale) };
	FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Rule, ESlateDrawEffect::None, HungerColor.CopyWithNewOpacity(0.8f * Alpha), false, 1.f);
	PaintText(Geo, Out, Layer + 1, Str, Font, P, LineColor.CopyWithNewOpacity(0.95f * Alpha));
}
