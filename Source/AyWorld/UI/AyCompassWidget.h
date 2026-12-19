#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "AyCompassWidget.generated.h"

class UTexture2D;
class UFont;
class UAySurvivalComponent;
class UAyInventoryComponent;

UCLASS()
class AYWORLD_API UAyCompassWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Compass") float BandWidth = 640.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Compass") float VisibleDegrees = 120.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Compass") float TopMargin = 36.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Compass") float Opacity = 0.9f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Compass") FLinearColor LineColor = FLinearColor(0.949f, 0.937f, 0.914f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Compass") FLinearColor AccentColor = FLinearColor(0.247f, 0.663f, 0.647f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Compass") int32 FontSize = 16;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD") FLinearColor HealthColor = FLinearColor(0.479f, 0.056f, 0.042f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD") FLinearColor StaminaColor = FLinearColor(0.050f, 0.397f, 0.376f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD") FLinearColor HungerColor = FLinearColor(0.807f, 0.539f, 0.195f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD") FLinearColor SmokeColor = FLinearColor(0.055f, 0.078f, 0.094f, 0.6f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD") float GaugeRestOpacity = 0.75f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD") float MinimapSize = 230.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD") float MinimapMargin = 44.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD") float HotbarRestOpacity = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD")
	TSoftObjectPtr<UTexture2D> BarStrokeTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Textures/T_UI_BarStroke.T_UI_BarStroke")));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD")
	TSoftObjectPtr<UTexture2D> HeartIcon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Textures/T_UI_Icon_Heart.T_UI_Icon_Heart")));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD")
	TSoftObjectPtr<UTexture2D> WheatIcon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Textures/T_UI_Icon_Wheat.T_UI_Icon_Wheat")));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD")
	TSoftObjectPtr<UTexture2D> RunIcon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Textures/T_UI_Icon_Run.T_UI_Icon_Run")));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|HUD")
	TSoftObjectPtr<UFont> TextFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/UI/Fonts/F_InterRegular.F_InterRegular")));

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FSlateFontInfo MakeFont(float Size) const;
	FSlateBrush MakeBrush(UTexture2D* Texture);
	void PaintVitals(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const UAySurvivalComponent& Surv, float Scale, float Now) const;
	void PaintHotbar(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const UAyInventoryComponent& Inv, float Scale, float Now) const;
	void PaintMinimap(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const class AAyWorldCharacter& Char, float Scale) const;
	void PaintNotice(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const class AAyWorldCharacter& Char, float Scale) const;
	void PaintGainToast(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const UAyInventoryComponent& Inv, float Scale, float Now) const;
	void PaintBar(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const FVector2D& Pos, const FVector2D& BarSize, float Fraction, const FLinearColor& Fill, float Alpha) const;
	void PaintText(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const FString& Str, const FSlateFontInfo& Font, const FVector2D& Pos, const FLinearColor& Color) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> LoadedAssets;

	UPROPERTY(Transient)
	TObjectPtr<UFont> LoadedFont;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> MinimapMID;

	float MinimapSpanNow = 36000.f;

	FSlateBrush StrokeBrush;
	FSlateBrush HeartBrush;
	FSlateBrush WheatBrush;
	FSlateBrush RunBrush;
	FSlateRoundedBoxBrush DiscBrush = FSlateRoundedBoxBrush(FLinearColor::White, 512.f);
	TMap<FName, FSlateBrush> ItemBrushes;
};
