#include "LastRoadTarget.h"

#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

ALastRoadTarget::ALastRoadTarget()
{
    PrimaryActorTick.bCanEverTick = false;

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(Mesh);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (SphereAsset.Succeeded())
    {
        Mesh->SetStaticMesh(SphereAsset.Object);
    }

    Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Mesh->SetCollisionProfileName(TEXT("BlockAll"));
    Mesh->SetRelativeScale3D(FVector(1.5f, 1.5f, 1.5f));
}

void ALastRoadTarget::InitializeTarget(bool bInIsBoss, const FString& InDisplayName)
{
    bIsBoss = bInIsBoss;
    DisplayName = InDisplayName;
    MaxHealth = bIsBoss ? 1000.0f : 150.0f;
    Health = MaxHealth;
    Mesh->SetRelativeScale3D(bIsBoss ? FVector(4.0f, 4.0f, 4.0f) : FVector(1.5f, 1.5f, 1.5f));
}

void ALastRoadTarget::ApplyDamage(float Damage)
{
    if (Health <= 0.0f || Damage <= 0.0f)
    {
        return;
    }

    Health = FMath::Max(0.0f, Health - Damage);
    if (Health <= 0.0f)
    {
        Destroy();
    }
}
