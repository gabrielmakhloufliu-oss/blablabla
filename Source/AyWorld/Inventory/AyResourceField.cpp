#include "Inventory/AyResourceField.h"
#include "Inventory/AyInventoryComponent.h"
#include "AyWorldCharacter.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

AAyResourceField::AAyResourceField()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 5.f;
	Instances = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Instances"));
	RootComponent = Instances;
	Instances->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Instances->SetCollisionResponseToAllChannels(ECR_Ignore);
	Instances->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Instances->SetCanEverAffectNavigation(false);
	Instances->SetCullDistances(0, 12000);
	Instances->bCastDynamicShadow = true;
}

void AAyResourceField::BeginPlay()
{
	Super::BeginPlay();
	const int32 N = Instances->GetInstanceCount();
	Hidden.Init(false, N);
	Original.SetNum(N);
	for (int32 i = 0; i < N; ++i)
	{
		Instances->GetInstanceTransform(i, Original[i], true);
	}
}

int32 AAyResourceField::Harvest(int32 Index, AAyWorldCharacter* By)
{
	if (!By || !Hidden.IsValidIndex(Index) || Hidden[Index])
	{
		return 0;
	}
	UAyInventoryComponent* Inv = By->GetInventoryComponent();
	if (!Inv)
	{
		return 0;
	}
	const int32 Want = FMath::RandRange(CountRange.X, FMath::Max(CountRange.X, CountRange.Y));
	const int32 Got = Inv->AddItem(ItemId, Want);
	if (Got <= 0)
	{
		return 0;
	}
	Hidden[Index] = true;
	FTransform T = Original[Index];
	T.SetScale3D(FVector(0.001f));
	T.AddToTranslation(FVector(0.f, 0.f, -500.f));
	Instances->UpdateInstanceTransform(Index, T, true, true, true);
	Regrow.Add(TPair<int32, float>(Index, GetWorld()->GetTimeSeconds() + RegrowTime));
	if (PickSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PickSound, Original[Index].GetLocation(), 0.8f, FMath::FRandRange(0.95f, 1.05f));
	}
	return Got;
}

void AAyResourceField::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Now = GetWorld()->GetTimeSeconds();
	for (int32 i = Regrow.Num() - 1; i >= 0; --i)
	{
		if (Now >= Regrow[i].Value)
		{
			const int32 Idx = Regrow[i].Key;
			Hidden[Idx] = false;
			Instances->UpdateInstanceTransform(Idx, Original[Idx], true, true, true);
			Regrow.RemoveAtSwap(i);
		}
	}
}
