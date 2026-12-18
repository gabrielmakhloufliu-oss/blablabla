#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LastRoadTarget.generated.h"

class UStaticMeshComponent;

UCLASS()
class LASTROADUNREAL_API ALastRoadTarget : public AActor
{
    GENERATED_BODY()

public:
    ALastRoadTarget();

    void InitializeTarget(bool bInIsBoss, const FString& InDisplayName);
    void ApplyDamage(float Damage);
    float GetHealth() const { return Health; }
    const FString& GetDisplayName() const { return DisplayName; }

protected:
    UPROPERTY(VisibleAnywhere, Category = "Target")
    TObjectPtr<UStaticMeshComponent> Mesh;

    float MaxHealth = 100.0f;
    float Health = 100.0f;
    bool bIsBoss = false;
    FString DisplayName = TEXT("Cible");
};
