#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LastRoadCharacter.generated.h"

class UCameraComponent;
class UInputComponent;
class ULastRoadWeaponComponent;
class USpringArmComponent;

UCLASS()
class LASTROADUNREAL_API ALastRoadCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ALastRoadCharacter();

    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    void AddUpgradePoints(int32 Amount);
    bool SpendUpgradePoint();
    int32 GetUpgradePoints() const { return UpgradePoints; }
    ULastRoadWeaponComponent* GetWeaponComponent() const { return WeaponComponent; }

protected:
    virtual void BeginPlay() override;

    void MoveForward(float Value);
    void MoveRight(float Value);
    void Turn(float Value);
    void LookUp(float Value);
    void Fire();
    void Reload();
    void UpgradeWeapon();
    void SelectWeapon1();
    void SelectWeapon2();
    void SelectWeapon3();

    UPROPERTY(VisibleAnywhere, Category = "Camera")
    TObjectPtr<USpringArmComponent> SpringArm;

    UPROPERTY(VisibleAnywhere, Category = "Camera")
    TObjectPtr<UCameraComponent> Camera;

    UPROPERTY(VisibleAnywhere, Category = "Equipment")
    TObjectPtr<ULastRoadWeaponComponent> WeaponComponent;

    UPROPERTY(VisibleAnywhere, Category = "Progression")
    int32 UpgradePoints = 0;
};
