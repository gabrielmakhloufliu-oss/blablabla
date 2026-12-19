#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Subsystems/WorldSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "AyWorldMap.generated.h"

class UTexture2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTextBlock;
class UFont;

USTRUCT(BlueprintType)
struct FAyMapRegion
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	FText Resources;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	FVector2D Center = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	float Radius = 30000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	FVector TravelPoint = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	float TravelYaw = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	bool bLandmark = false;
};

UCLASS(BlueprintType)
class AYWORLD_API UAyWorldMapData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	TObjectPtr<UTexture2D> MapTexture;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	FVector2D WorldMin = FVector2D(0.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	FVector2D WorldMax = FVector2D(201600.f, 201600.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	TArray<FAyMapRegion> Regions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	TObjectPtr<UMaterialInterface> MapMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	float RevealRadius = 11000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Map")
	FVector2D MinimapSpan = FVector2D(36000.f, 70000.f);
};

UCLASS()
class AYWORLD_API UAyMapSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UAyMapSubsystem* Get(const UWorld* World);

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return Data != nullptr; }
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	const UAyWorldMapData* GetData() const { return Data; }
	UTexture2D* GetFogTexture() const { return FogTexture; }
	FVector2D WorldToUV(const FVector& World) const;
	static float YawToMapAngle(float Yaw) { return Yaw; }
	bool IsRegionFound(int32 Index) const { return Found.IsValidIndex(Index) && Found[Index]; }
	float GetExploredFraction() const;

	void RevealAll();

private:
	void Reveal(const FVector2D& UV, float RadiusUV);
	void PushFog();

	UPROPERTY(Transient)
	TObjectPtr<UAyWorldMapData> Data;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> FogTexture;

	TArray<uint8> Fog;
	TArray<bool> Found;
	int32 Res = 256;
	float Timer = 0.f;
	bool bDirty = false;
	int32 Revealed = 0;
};

UCLASS(Abstract)
class AYWORLD_API UAyWorldMapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Map")
	TSoftObjectPtr<UFont> LabelFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/UI/Fonts/F_CormorantSB.F_CormorantSB")));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Map")
	TSoftObjectPtr<UFont> SmallFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/UI/Fonts/F_InterRegular.F_InterRegular")));

	DECLARE_MULTICAST_DELEGATE(FOnClose);
	FOnClose OnCloseRequested;

	FVector2D UVToAbsolute(const FVector2D& UV) const;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	void MapRect(const FVector2D& Size, FVector2D& OutPos, float& OutSide) const;
	FVector2D UVToScreen(const FVector2D& UV, const FVector2D& Pos, float Side) const;
	void RefreshLegend();
	void ClampView();
	int32 RegionAt(const FGeometry& Geo, const FVector2D& Local) const;
	void TravelToRegion(int32 Index);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MapMID;

	UPROPERTY(Transient)
	TObjectPtr<UFont> LoadedLabelFont;

	UPROPERTY(Transient)
	TObjectPtr<UFont> LoadedSmallFont;

	FVector2D ViewCenter = FVector2D(0.5f, 0.5f);
	float ViewSpan = 1.f;
	FVector2D PanInput = FVector2D::ZeroVector;
	FVector2D StickPan = FVector2D::ZeroVector;
	float ZoomInput = 0.f;
	bool bDragging = false;
	FVector2D DragLast = FVector2D::ZeroVector;
	float OpenTime = 0.f;
	float LegendTimer = 0.f;
	int32 HoverRegion = -1;
	float DragDistance = 0.f;
};
