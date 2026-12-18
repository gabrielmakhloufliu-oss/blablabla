#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LastRoadHUD.generated.h"

UCLASS()
class LASTROADUNREAL_API ALastRoadHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
};
