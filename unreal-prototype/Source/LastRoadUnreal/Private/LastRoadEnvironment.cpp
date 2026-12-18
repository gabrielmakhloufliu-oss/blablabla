#include "LastRoadEnvironment.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

ALastRoadEnvironment::ALastRoadEnvironment()
{
    PrimaryActorTick.bCanEverTick = false;

    USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(SceneRoot);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    UStaticMesh* CubeMesh = CubeAsset.Succeeded() ? CubeAsset.Object : nullptr;
    UStaticMesh* SphereMesh = SphereAsset.Succeeded() ? SphereAsset.Object : nullptr;

    auto AddCube = [this, SceneRoot, CubeMesh](const FName& Name, const FVector& Location, const FVector& Scale, bool bCollision)
    {
        UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Mesh->SetupAttachment(SceneRoot);
        Mesh->SetStaticMesh(CubeMesh);
        Mesh->SetRelativeLocation(Location);
        Mesh->SetRelativeScale3D(Scale);
        Mesh->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        if (bCollision)
        {
            Mesh->SetCollisionProfileName(TEXT("BlockAll"));
        }
    };

    auto AddSphere = [this, SceneRoot, SphereMesh](const FName& Name, const FVector& Location, const FVector& Scale)
    {
        UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Mesh->SetupAttachment(SceneRoot);
        Mesh->SetStaticMesh(SphereMesh);
        Mesh->SetRelativeLocation(Location);
        Mesh->SetRelativeScale3D(Scale);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    };

    AddCube(TEXT("Ground"), FVector(0.0f, 0.0f, -25.0f), FVector(120.0f, 120.0f, 0.5f), true);

    AddCube(TEXT("RockA"), FVector(1500.0f, -1000.0f, 100.0f), FVector(2.0f, 2.0f, 2.0f), true);
    AddCube(TEXT("RockB"), FVector(-1200.0f, -1600.0f, 150.0f), FVector(3.0f, 2.0f, 3.0f), true);
    AddCube(TEXT("RockC"), FVector(1800.0f, 1800.0f, 80.0f), FVector(1.5f, 1.5f, 1.5f), true);

    AddCube(TEXT("TreeTrunkA"), FVector(-1800.0f, 1200.0f, 250.0f), FVector(0.5f, 0.5f, 5.0f), true);
    AddSphere(TEXT("TreeLeavesA"), FVector(-1800.0f, 1200.0f, 600.0f), FVector(3.0f, 3.0f, 3.0f));
    AddCube(TEXT("TreeTrunkB"), FVector(2200.0f, -2200.0f, 250.0f), FVector(0.5f, 0.5f, 5.0f), true);
    AddSphere(TEXT("TreeLeavesB"), FVector(2200.0f, -2200.0f, 600.0f), FVector(3.0f, 3.0f, 3.0f));
    AddCube(TEXT("TreeTrunkC"), FVector(-2400.0f, -800.0f, 250.0f), FVector(0.5f, 0.5f, 5.0f), true);
    AddSphere(TEXT("TreeLeavesC"), FVector(-2400.0f, -800.0f, 600.0f), FVector(3.0f, 3.0f, 3.0f));

    AddCube(TEXT("CampCrateA"), FVector(500.0f, 500.0f, 50.0f), FVector(1.0f, 1.0f, 1.0f), true);
    AddCube(TEXT("CampCrateB"), FVector(650.0f, 500.0f, 50.0f), FVector(1.0f, 1.0f, 1.0f), true);
    AddCube(TEXT("CampTable"), FVector(550.0f, 700.0f, 75.0f), FVector(2.0f, 1.0f, 1.5f), true);

    AddCube(TEXT("TowerPillarA"), FVector(-100.0f, 4400.0f, 500.0f), FVector(1.0f, 1.0f, 10.0f), true);
    AddCube(TEXT("TowerPillarB"), FVector(100.0f, 4400.0f, 500.0f), FVector(1.0f, 1.0f, 10.0f), true);
    AddCube(TEXT("TowerPillarC"), FVector(-100.0f, 4600.0f, 500.0f), FVector(1.0f, 1.0f, 10.0f), true);
    AddCube(TEXT("TowerPillarD"), FVector(100.0f, 4600.0f, 500.0f), FVector(1.0f, 1.0f, 10.0f), true);
    AddCube(TEXT("TowerTop"), FVector(0.0f, 4500.0f, 1000.0f), FVector(3.0f, 3.0f, 1.0f), true);
}
