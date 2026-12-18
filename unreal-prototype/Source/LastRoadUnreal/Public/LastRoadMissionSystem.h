#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LastRoadMissionSystem.generated.h"

class ALastRoadTarget;

UCLASS()
class LASTROADUNREAL_API ALastRoadMissionSystem : public AActor
{
    GENERATED_BODY()

public:
    ALastRoadMissionSystem();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    TArray<TWeakObjectPtr<ALastRoadTarget>> Nests;
    TWeakObjectPtr<ALastRoadTarget> Boss;
    int32 PreviousAliveNests = 0;
    bool bBossSpawned = false;
    bool bBossDefeated = false;

    void SpawnBoss();
    void AwardUpgradePoints(int32 Amount);
};
