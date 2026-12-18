#include "LastRoadMissionSystem.h"

#include "LastRoadCharacter.h"
#include "LastRoadTarget.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

ALastRoadMissionSystem::ALastRoadMissionSystem()
{
    PrimaryActorTick.bCanEverTick = true;
}

void ALastRoadMissionSystem::BeginPlay()
{
    Super::BeginPlay();

    if (!GetWorld())
    {
        return;
    }

    const FVector NestLocations[] =
    {
        FVector(3000.0f, 0.0f, 100.0f),
        FVector(-3000.0f, 0.0f, 100.0f),
        FVector(0.0f, 3000.0f, 100.0f),
        FVector(0.0f, -3000.0f, 100.0f)
    };

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    for (int32 Index = 0; Index < 4; ++Index)
    {
        ALastRoadTarget* Nest = GetWorld()->SpawnActor<ALastRoadTarget>(ALastRoadTarget::StaticClass(), NestLocations[Index], FRotator::ZeroRotator, Params);
        if (Nest)
        {
            Nest->InitializeTarget(false, FString::Printf(TEXT("Nid %d"), Index + 1));
            Nests.Add(Nest);
        }
    }

    PreviousAliveNests = Nests.Num();

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(4, 10.0f, FColor::Yellow, TEXT("Histoire : les Terres Mutrees sont envahies. Detruisez les 4 nids puis affrontez Gorgath."));
    }
}

void ALastRoadMissionSystem::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (!GetWorld() || bBossDefeated)
    {
        return;
    }

    int32 AliveNests = 0;
    for (const TWeakObjectPtr<ALastRoadTarget>& Nest : Nests)
    {
        if (Nest.IsValid() && Nest->GetHealth() > 0.0f)
        {
            ++AliveNests;
        }
    }

    if (AliveNests < PreviousAliveNests)
    {
        const int32 DestroyedCount = PreviousAliveNests - AliveNests;
        PreviousAliveNests = AliveNests;
        AwardUpgradePoints(DestroyedCount);

        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(4, 5.0f, FColor::Green, FString::Printf(TEXT("Nid detruit. Il en reste %d."), AliveNests));
        }
    }

    if (AliveNests == 0 && !bBossSpawned)
    {
        SpawnBoss();
    }

    if (bBossSpawned && !bBossDefeated && (!Boss.IsValid() || Boss->GetHealth() <= 0.0f))
    {
        bBossDefeated = true;
        AwardUpgradePoints(3);

        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(4, 10.0f, FColor::Green, TEXT("Gorgath est vaincu. La Derniere Route est sauvee."));
        }
    }
}

void ALastRoadMissionSystem::SpawnBoss()
{
    if (!GetWorld())
    {
        return;
    }

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    ALastRoadTarget* BossActor = GetWorld()->SpawnActor<ALastRoadTarget>(ALastRoadTarget::StaticClass(), FVector(0.0f, 4500.0f, 200.0f), FRotator::ZeroRotator, Params);
    if (BossActor)
    {
        BossActor->InitializeTarget(true, TEXT("Gorgath"));
        Boss = BossActor;
        bBossSpawned = true;

        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(4, 8.0f, FColor::Red, TEXT("Gorgath apparait a la Tour Noire."));
        }
    }
}

void ALastRoadMissionSystem::AwardUpgradePoints(int32 Amount)
{
    APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
    if (ALastRoadCharacter* Character = Cast<ALastRoadCharacter>(PlayerPawn))
    {
        Character->AddUpgradePoints(Amount);
    }
}
