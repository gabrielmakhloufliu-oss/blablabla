#include "World/AyFoliageCell.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AAyFoliageCell::AAyFoliageCell()
{
	PrimaryActorTick.bCanEverTick = false;
	Instances = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Instances"));
	RootComponent = Instances;
	Instances->SetMobility(EComponentMobility::Static);
	Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Instances->SetCanEverAffectNavigation(false);
}

void AAyFoliageCell::SetInstances(UStaticMesh* Mesh, const TArray<FTransform>& Transforms, int32 CullStart, int32 CullEnd, bool bCollision, bool bShadows)
{
	Instances->ClearInstances();
	Instances->SetStaticMesh(Mesh);
	Instances->SetCullDistances(CullStart, CullEnd);
	Instances->SetCastShadow(bShadows);
	if (bCollision)
	{
		Instances->SetCollisionProfileName(TEXT("BlockAll"));
		Instances->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	else
	{
		Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Instances->AddInstances(Transforms, false, true);
	Modify();
}
