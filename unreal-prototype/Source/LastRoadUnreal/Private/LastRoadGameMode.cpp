#include "LastRoadGameMode.h"

#include "LastRoadCharacter.h"
#include "LastRoadEnvironment.h"
#include "LastRoadHUD.h"
#include "LastRoadMissionSystem.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

ALastRoadGameMode::ALastRoadGameMode()
{
    DefaultPawnClass = ALastRoadCharacter::StaticClass();
    HUDClass = ALastRoadHUD::StaticClass();
}

void ALastRoadGameMode::BeginPlay()
{
    Super::BeginPlay();

    if (!GetWorld())
    {
        return;
    }

    if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0))
    {
        PlayerPawn->SetActorLocation(FVector(0.0f, 0.0f, 100.0f));
    }

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    GetWorld()->SpawnActor<ALastRoadEnvironment>(ALastRoadEnvironment::StaticClass(), FTransform::Identity, Params);
    GetWorld()->SpawnActor<ALastRoadMissionSystem>(ALastRoadMissionSystem::StaticClass(), FTransform::Identity, Params);
}
