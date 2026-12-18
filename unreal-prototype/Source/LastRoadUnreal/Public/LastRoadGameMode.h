#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LastRoadGameMode.generated.h"

UCLASS()
class LASTROADUNREAL_API ALastRoadGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ALastRoadGameMode();

    virtual void BeginPlay() override;
};
