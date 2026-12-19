#include "AyFoliageLibrary.h"

#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/NaniteAssemblyData.h"
#include "NaniteAssemblyDataBuilder.h"
#include "ReferenceSkeleton.h"
#include "Materials/MaterialInterface.h"
#include "UObject/SoftObjectPath.h"

DEFINE_LOG_CATEGORY_STATIC(LogAyFoliage, Log, All);

int32 UAyFoliageLibrary::GetNaniteAssemblyNodeCount(UStaticMesh* Mesh)
{
	return Mesh ? Mesh->GetNaniteSettings().NaniteAssemblyData.Nodes.Num() : 0;
}

int32 UAyFoliageLibrary::GetSkeletalNaniteAssemblyNodeCount(USkeletalMesh* Mesh)
{
	return Mesh ? Mesh->GetNaniteSettings().NaniteAssemblyData.Nodes.Num() : 0;
}

int32 UAyFoliageLibrary::ApplyNaniteAssemblyFromSkeletalMesh(USkeletalMesh* Source, UStaticMesh* Target, const FString& SkeletalPartPrefix)
{
	if (!Source || !Target)
	{
		UE_LOG(LogAyFoliage, Error, TEXT("Source ou cible nulle"));
		return -1;
	}
	const FNaniteAssemblyData& Src = Source->GetNaniteSettings().NaniteAssemblyData;
	if (!Src.IsValid())
	{
		UE_LOG(LogAyFoliage, Error, TEXT("%s : aucune donnée d'assemblage Nanite"), *Source->GetName());
		return -1;
	}

	const FReferenceSkeleton& RefSkel = Source->GetRefSkeleton();
	const TArray<FTransform>& LocalPose = RefSkel.GetRefBonePose();
	TArray<FTransform> ComponentPose;
	ComponentPose.SetNum(LocalPose.Num());
	for (int32 i = 0; i < LocalPose.Num(); ++i)
	{
		const int32 Parent = RefSkel.GetParentIndex(i);
		ComponentPose[i] = (Parent == INDEX_NONE) ? LocalPose[i] : LocalPose[i] * ComponentPose[Parent];
	}

	FNaniteAssemblyDataBuilder Builder;
	const TArray<FStaticMaterial>& TargetMaterials = Target->GetStaticMaterials();
	const int32 NumSlots = TargetMaterials.Num();
	Builder.SetNumMaterialSlots(NumSlots);
	for (int32 i = 0; i < NumSlots; ++i)
	{
		Builder.SetMaterial(i, TargetMaterials[i].MaterialInterface);
		Builder.RemapBaseMeshMaterial(i, i);
	}

	TArray<int32> PartIndexMap;
	PartIndexMap.SetNum(Src.Parts.Num());
	for (int32 p = 0; p < Src.Parts.Num(); ++p)
	{
		const FNaniteAssemblyPart& Part = Src.Parts[p];
		FString PackagePath = Part.MeshObjectPath.GetLongPackageName();
		FString AssetName = Part.MeshObjectPath.GetAssetName();
		FString Dir, Leaf;
		PackagePath.Split(TEXT("/"), &Dir, &Leaf, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		if (!SkeletalPartPrefix.IsEmpty() && AssetName.StartsWith(SkeletalPartPrefix))
		{
			AssetName.RightChopInline(SkeletalPartPrefix.Len());
		}
		const FString StaticPath = FString::Printf(TEXT("%s/%s.%s"), *Dir, *AssetName, *AssetName);
		UStaticMesh* PartMesh = LoadObject<UStaticMesh>(nullptr, *StaticPath);
		if (!PartMesh)
		{
			PartMesh = Cast<UStaticMesh>(Part.MeshObjectPath.TryLoad());
		}
		if (!PartMesh)
		{
			UE_LOG(LogAyFoliage, Error, TEXT("Partie %d : StaticMesh introuvable (%s ni %s)"), p, *StaticPath, *Part.MeshObjectPath.ToString());
			PartIndexMap[p] = INDEX_NONE;
			continue;
		}
		const int32 Idx = Builder.AddPart(FSoftObjectPath(PartMesh), 0);
		PartIndexMap[p] = Idx;
		for (int32 Local = 0; Local < Part.MaterialRemap.Num(); ++Local)
		{
			const int32 Final = Part.MaterialRemap[Local];
			if (Final >= 0 && Final < NumSlots)
			{
				Builder.RemapPartMaterial(Idx, Local, Final);
			}
		}
		UE_LOG(LogAyFoliage, Log, TEXT("Partie %d : %s (remap %d)"), p, *PartMesh->GetPathName(), Part.MaterialRemap.Num());
	}

	int32 NumNodes = 0, NumBoneRelative = 0;
	for (const FNaniteAssemblyNode& Node : Src.Nodes)
	{
		if (!PartIndexMap.IsValidIndex(Node.PartIndex) || PartIndexMap[Node.PartIndex] == INDEX_NONE)
		{
			continue;
		}
		FTransform Local(Node.Transform);
		if (Node.TransformSpace == ENaniteAssemblyNodeTransformSpace::BoneRelative && Node.BoneInfluences.Num() > 0)
		{
			int32 Bone = INDEX_NONE;
			float Best = -1.f;
			for (const FNaniteAssemblyBoneInfluence& Inf : Node.BoneInfluences)
			{
				if (Inf.BoneWeight > Best && ComponentPose.IsValidIndex(Inf.BoneIndex))
				{
					Best = Inf.BoneWeight;
					Bone = Inf.BoneIndex;
				}
			}
			if (Bone != INDEX_NONE)
			{
				Local = Local * ComponentPose[Bone];
			}
			++NumBoneRelative;
		}
		Builder.AddNode(PartIndexMap[Node.PartIndex], FTransform3f(Local), ENaniteAssemblyNodeTransformSpace::Local);
		++NumNodes;
	}

	Target->Modify();
	if (!Builder.ApplyToStaticMesh(*Target))
	{
		UE_LOG(LogAyFoliage, Error, TEXT("ApplyToStaticMesh a échoué pour %s"), *Target->GetName());
		return -1;
	}
	FMeshNaniteSettings Settings = Target->GetNaniteSettings();
	if (!Settings.bEnabled)
	{
		Settings.bEnabled = true;
		Target->SetNaniteSettings(Settings);
	}
	Target->Build();
	Target->PostEditChange();
	Target->MarkPackageDirty();
	UE_LOG(LogAyFoliage, Log, TEXT("%s : %d parties, %d nœuds (%d en espace os), %d matériaux"), *Target->GetName(),
		Builder.GetData().Parts.Num(), NumNodes, NumBoneRelative, Target->GetStaticMaterials().Num());
	return NumNodes;
}
