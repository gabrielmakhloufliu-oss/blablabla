#include "AyLandscapeLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpression.h"

#include "Editor.h"
#include "Engine/World.h"
#include "Landscape.h"
#include "LandscapeProxy.h"
#include "LandscapeInfo.h"
#include "LandscapeSubsystem.h"
#include "LandscapeImportHelper.h"
#include "LandscapeFileFormatInterface.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogAyLandscape, Log, All);

ALandscape* UAyLandscapeLibrary::CreateLandscapeFromHeightmap(const FString& HeightmapFile, FVector Location, FVector Scale,
	int32 QuadsPerSection, int32 SectionsPerComponent, int32 ComponentCountX, int32 ComponentCountY,
	UMaterialInterface* Material, int32 WorldPartitionGridSize, bool bEnableNanite, bool bFlipYAxis)
{
	if (!GEditor)
	{
		UE_LOG(LogAyLandscape, Error, TEXT("GEditor indisponible"));
		return nullptr;
	}
	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!World)
	{
		UE_LOG(LogAyLandscape, Error, TEXT("Aucun monde éditeur"));
		return nullptr;
	}
	if (!FPaths::FileExists(HeightmapFile))
	{
		UE_LOG(LogAyLandscape, Error, TEXT("Heightmap introuvable : %s"), *HeightmapFile);
		return nullptr;
	}

	FLandscapeImportDescriptor Descriptor;
	FText Message;
	ELandscapeImportResult Result = FLandscapeImportHelper::GetHeightmapImportDescriptor(HeightmapFile,   true, bFlipYAxis, Descriptor, Message);
	if (Result == ELandscapeImportResult::Error || Descriptor.ImportResolutions.Num() == 0)
	{
		UE_LOG(LogAyLandscape, Error, TEXT("Descripteur heightmap : %s"), *Message.ToString());
		return nullptr;
	}
	const FLandscapeImportResolution FileRes = Descriptor.ImportResolutions[0];
	TArray<uint16> FileData;
	Result = FLandscapeImportHelper::GetHeightmapImportData(Descriptor, 0, FileData, Message);
	if (Result == ELandscapeImportResult::Error)
	{
		UE_LOG(LogAyLandscape, Error, TEXT("Lecture heightmap : %s"), *Message.ToString());
		return nullptr;
	}
	UE_LOG(LogAyLandscape, Log, TEXT("Heightmap %s : %ux%u, %d valeurs"), *HeightmapFile, FileRes.Width, FileRes.Height, FileData.Num());

	const int32 QuadsPerComponent = SectionsPerComponent * QuadsPerSection;
	const int32 SizeX = ComponentCountX * QuadsPerComponent + 1;
	const int32 SizeY = ComponentCountY * QuadsPerComponent + 1;
	TArray<uint16> HeightData;
	if ((int32)FileRes.Width != SizeX || (int32)FileRes.Height != SizeY)
	{
		UE_LOG(LogAyLandscape, Warning, TEXT("Recadrage centré %ux%u -> %dx%d"), FileRes.Width, FileRes.Height, SizeX, SizeY);
		FLandscapeImportHelper::TransformHeightmapImportData(FileData, HeightData, FileRes, FLandscapeImportResolution(SizeX, SizeY), ELandscapeImportTransformType::ExpandCentered);
	}
	else
	{
		HeightData = MoveTemp(FileData);
	}

	TMap<FGuid, TArray<uint16>> HeightDataPerLayers;
	HeightDataPerLayers.Add(FGuid(), MoveTemp(HeightData));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> MaterialLayerDataPerLayers;
	MaterialLayerDataPerLayers.Add(FGuid(), TArray<FLandscapeImportLayerInfo>());

	const FVector Offset = FTransform(FRotator::ZeroRotator, FVector::ZeroVector, Scale)
		.TransformVector(FVector(-ComponentCountX * QuadsPerComponent / 2.0, -ComponentCountY * QuadsPerComponent / 2.0, 0.0));
	ALandscape* Landscape = World->SpawnActor<ALandscape>(Location + Offset, FRotator::ZeroRotator);
	if (!Landscape)
	{
		UE_LOG(LogAyLandscape, Error, TEXT("SpawnActor<ALandscape> a échoué"));
		return nullptr;
	}
	Landscape->LandscapeMaterial = Material;
	Landscape->SetActorRelativeScale3D(Scale);
	Landscape->StaticLightingLOD = FMath::DivideAndRoundUp(FMath::CeilLogTwo((SizeX * SizeY) / (2048 * 2048) + 1), (uint32)2);
	Landscape->Import(FGuid::NewGuid(), 0, 0, SizeX - 1, SizeY - 1, SectionsPerComponent, QuadsPerSection, HeightDataPerLayers,
		*HeightmapFile, MaterialLayerDataPerLayers, ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());

	ULandscapeInfo* Info = Landscape->GetLandscapeInfo();
	if (!Info)
	{
		UE_LOG(LogAyLandscape, Error, TEXT("Pas de LandscapeInfo après import"));
		return Landscape;
	}
	Info->UpdateLayerInfoMap(Landscape);
	Landscape->SetActorLabel(TEXT("Landscape"));

	if (!Landscape->CanHaveLayersContent())
	{
		UE_LOG(LogAyLandscape, Warning, TEXT("Landscape sans Edit Layers : conversion"));
		Landscape->ConvertNonEditLayerLandscape();
	}
	UE_LOG(LogAyLandscape, Log, TEXT("Landscape créé : %dx%d quads, %dx%d composants, Edit Layers=%d"), SizeX - 1, SizeY - 1, ComponentCountX, ComponentCountY, Landscape->CanHaveLayersContent() ? 1 : 0);

	if (WorldPartitionGridSize > 0)
	{
		if (ULandscapeSubsystem* Subsystem = World->GetSubsystem<ULandscapeSubsystem>())
		{
			Subsystem->ChangeGridSize(Info, (uint32)WorldPartitionGridSize);
			UE_LOG(LogAyLandscape, Log, TEXT("Grille World Partition : %d composants par proxy"), WorldPartitionGridSize);
		}
	}

	if (bEnableNanite)
	{
		SetLandscapeNanite(Landscape, true);
	}
	return Landscape;
}

bool UAyLandscapeLibrary::SetLandscapeNanite(ALandscape* Landscape, bool bEnable)
{
	if (!Landscape)
	{
		return false;
	}
	FBoolProperty* Property = CastField<FBoolProperty>(ALandscapeProxy::StaticClass()->FindPropertyByName(FName(TEXT("bEnableNanite"))));
	if (!Property)
	{
		UE_LOG(LogAyLandscape, Error, TEXT("Propriété bEnableNanite introuvable"));
		return false;
	}
	Landscape->Modify();
	Property->SetPropertyValue_InContainer(Landscape, bEnable);
	FPropertyChangedEvent Event(Property, EPropertyChangeType::ValueSet);
	Landscape->PostEditChangeProperty(Event);
	UE_LOG(LogAyLandscape, Log, TEXT("Nanite landscape = %d"), bEnable ? 1 : 0);
	return true;
}

FString UAyLandscapeLibrary::GetMaterialDisplacementNode(UMaterial* Material)
{
	const UMaterialEditorOnlyData* Data = Material ? Material->GetEditorOnlyData() : nullptr;
	return Data && Data->Displacement.Expression ? Data->Displacement.Expression->GetName() : FString();
}

bool UAyLandscapeLibrary::SetMaterialDisplacementNode(UMaterial* Material, UMaterialExpression* Expression)
{
	UMaterialEditorOnlyData* Data = Material ? Material->GetEditorOnlyData() : nullptr;
	if (!Data)
	{
		return false;
	}
	Material->PreEditChange(nullptr);
	if (Expression)
	{
		Data->Displacement.Connect(0, Expression);
	}
	else
	{
		Data->Displacement.Expression = nullptr;
	}
	Material->PostEditChange();
	Material->MarkPackageDirty();
	return true;
}
