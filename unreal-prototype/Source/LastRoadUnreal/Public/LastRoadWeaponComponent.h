#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LastRoadWeaponComponent.generated.h"

USTRUCT(BlueprintType)
struct FLastRoadWeaponState
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Weapon")
    FString DisplayName;

    UPROPERTY(EditAnywhere, Category = "Weapon")
    float Damage = 25.0f;

    UPROPERTY(EditAnywhere, Category = "Weapon")
    int32 ClipSize = 12;

    UPROPERTY(EditAnywhere, Category = "Weapon")
    int32 CurrentAmmo = 12;

    UPROPERTY(EditAnywhere, Category = "Weapon")
    int32 ReserveAmmo = 60;

    UPROPERTY(EditAnywhere, Category = "Weapon")
    float FireInterval = 0.35f;

    UPROPERTY(EditAnywhere, Category = "Weapon")
    int32 UpgradeLevel = 0;
};

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class LASTROADUNREAL_API ULastRoadWeaponComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    ULastRoadWeaponComponent();

    virtual void BeginPlay() override;

    void Fire();
    void Reload();
    void UpgradeCurrentWeapon();
    void SelectWeapon(int32 Index);
    FString GetWeaponStatus() const;

protected:
    UPROPERTY(EditAnywhere, Category = "Weapons")
    TArray<FLastRoadWeaponState> Weapons;

    int32 CurrentWeaponIndex = 0;
    float NextFireTime = 0.0f;

    void InitializeWeapons();
};
