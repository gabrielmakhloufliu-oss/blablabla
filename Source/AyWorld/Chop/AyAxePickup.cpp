#include "Chop/AyAxePickup.h"
#include "AyWorldCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"

AAyAxePickup::AAyAxePickup()
{
	PrimaryActorTick.bCanEverTick = false;

	BlockMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlockMesh"));
	BlockMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	RootComponent = BlockMesh;

	AxeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AxeMesh"));
	AxeMesh->SetupAttachment(BlockMesh);
	AxeMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	AxeMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

bool AAyAxePickup::PickUp(AAyWorldCharacter* Character)
{
	if (bTaken || !Character)
	{
		return false;
	}
	bTaken = true;
	if (PickupSound)
	{
		UGameplayStatics::PlaySound2D(this, PickupSound);
	}
	if (ItemId == TEXT("Lamp"))
	{
		Character->GiveLamp();
	}
	else
	{
		Character->EquipItem(ItemId);
	}
	AxeMesh->SetVisibility(false);
	AxeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	return true;
}
