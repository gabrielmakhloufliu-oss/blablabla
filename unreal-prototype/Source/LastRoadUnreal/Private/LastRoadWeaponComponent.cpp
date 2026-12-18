#include "LastRoadWeaponComponent.h"

#include "LastRoadCharacter.h"
#include "LastRoadTarget.h"
#include "CollisionQueryParams.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

ULastRoadWeaponComponent::ULastRoadWeaponComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void ULastRoadWeaponComponent::BeginPlay()
{
    Super::BeginPlay();

    if (Weapons.Num() == 0)
    {
        InitializeWeapons();
    }
}

void ULastRoadWeaponComponent::InitializeWeapons()
{
    auto MakeWeapon = [](const FString& Name, float Damage, int32 ClipSize, int32 ReserveAmmo, float FireInterval)
    {
        FLastRoadWeaponState Weapon;
        Weapon.DisplayName = Name;
        Weapon.Damage = Damage;
        Weapon.ClipSize = ClipSize;
        Weapon.CurrentAmmo = ClipSize;
        Weapon.ReserveAmmo = ReserveAmmo;
        Weapon.FireInterval = FireInterval;
        return Weapon;
    };

    Weapons.Reset();
    Weapons.Add(MakeWeapon(TEXT("Carabine"), 25.0f, 12, 60, 0.35f));
    Weapons.Add(MakeWeapon(TEXT("Fusil a pompe"), 60.0f, 6, 24, 0.9f));
    Weapons.Add(MakeWeapon(TEXT("Pistolet"), 18.0f, 15, 90, 0.25f));
    CurrentWeaponIndex = 0;
}

void ULastRoadWeaponComponent::Fire()
{
    if (!GetWorld() || !Weapons.IsValidIndex(CurrentWeaponIndex))
    {
        return;
    }

    FLastRoadWeaponState& Weapon = Weapons[CurrentWeaponIndex];
    const float Now = GetWorld()->GetTimeSeconds();
    if (Now < NextFireTime)
    {
        return;
    }

    if (Weapon.CurrentAmmo <= 0)
    {
        Reload();
        return;
    }

    APawn* OwnerPawn = Cast<APawn>(GetOwner());
    if (!OwnerPawn)
    {
        return;
    }

    NextFireTime = Now + Weapon.FireInterval;
    --Weapon.CurrentAmmo;

    FVector ViewLocation = FVector::ZeroVector;
    FRotator ViewRotation = FRotator::ZeroRotator;
    OwnerPawn->GetActorEyesViewPoint(ViewLocation, ViewRotation);

    const FVector TraceEnd = ViewLocation + ViewRotation.Vector() * 5000.0f;
    FHitResult Hit;
    FCollisionQueryParams Params(TEXT("LastRoadWeaponTrace"), true, OwnerPawn);

    if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, TraceEnd, ECC_Visibility, Params))
    {
        if (ALastRoadTarget* Target = Cast<ALastRoadTarget>(Hit.GetActor()))
        {
            Target->ApplyDamage(Weapon.Damage);

            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(2, 2.0f, FColor::Orange, FString::Printf(TEXT("%s touche %s"), *Weapon.DisplayName, *Target->GetDisplayName()));
            }
        }
    }
}

void ULastRoadWeaponComponent::Reload()
{
    if (!Weapons.IsValidIndex(CurrentWeaponIndex))
    {
        return;
    }

    FLastRoadWeaponState& Weapon = Weapons[CurrentWeaponIndex];
    const int32 NeededAmmo = Weapon.ClipSize - Weapon.CurrentAmmo;
    if (NeededAmmo <= 0)
    {
        return;
    }

    if (Weapon.ReserveAmmo <= 0)
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(2, 2.0f, FColor::Red, TEXT("Munitions reserve epuisees"));
        }
        return;
    }

    const int32 LoadedAmmo = FMath::Min(NeededAmmo, Weapon.ReserveAmmo);
    Weapon.CurrentAmmo += LoadedAmmo;
    Weapon.ReserveAmmo -= LoadedAmmo;
}

void ULastRoadWeaponComponent::UpgradeCurrentWeapon()
{
    if (!Weapons.IsValidIndex(CurrentWeaponIndex))
    {
        return;
    }

    FLastRoadWeaponState& Weapon = Weapons[CurrentWeaponIndex];
    if (Weapon.UpgradeLevel >= 3)
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(2, 2.0f, FColor::Yellow, TEXT(" Arme au niveau maximal"));
        }
        return;
    }

    ALastRoadCharacter* Character = Cast<ALastRoadCharacter>(GetOwner());
    if (!Character || !Character->SpendUpgradePoint())
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(2, 2.0f, FColor::Red, TEXT("Detruisez des nids pour gagner des points d'amelioration"));
        }
        return;
    }

    ++Weapon.UpgradeLevel;
    Weapon.Damage *= 1.25f;
    Weapon.ClipSize += 2;
    Weapon.CurrentAmmo = Weapon.ClipSize;
    Weapon.ReserveAmmo += 12;

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(2, 3.0f, FColor::Green, FString::Printf(TEXT("%s ameliore au niveau %d"), *Weapon.DisplayName, Weapon.UpgradeLevel + 1));
    }
}

void ULastRoadWeaponComponent::SelectWeapon(int32 Index)
{
    if (!Weapons.IsValidIndex(Index))
    {
        return;
    }

    CurrentWeaponIndex = Index;
    NextFireTime = 0.0f;

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(2, 2.0f, FColor::Cyan, GetWeaponStatus());
    }
}

FString ULastRoadWeaponComponent::GetWeaponStatus() const
{
    if (!Weapons.IsValidIndex(CurrentWeaponIndex))
    {
        return TEXT("Aucune arme");
    }

    const FLastRoadWeaponState& Weapon = Weapons[CurrentWeaponIndex];
    return FString::Printf(TEXT("%s | %d/%d | Niveau %d"), *Weapon.DisplayName, Weapon.CurrentAmmo, Weapon.ReserveAmmo, Weapon.UpgradeLevel + 1);
}
