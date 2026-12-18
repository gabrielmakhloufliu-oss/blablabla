#include "LastRoadHUD.h"

#include "LastRoadCharacter.h"
#include "LastRoadWeaponComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

void ALastRoadHUD::DrawHUD()
{
    Super::DrawHUD();

    if (!Canvas || !GEngine)
    {
        return;
    }

    APlayerController* PlayerController = GetOwningPlayerController();
    if (!PlayerController)
    {
        return;
    }

    ALastRoadCharacter* Character = Cast<ALastRoadCharacter>(PlayerController->GetPawn());
    if (!Character)
    {
        return;
    }

    const ULastRoadWeaponComponent* WeaponComponent = Character->GetWeaponComponent();
    const FString WeaponStatus = WeaponComponent ? WeaponComponent->GetWeaponStatus() : TEXT("Arme indisponible");
    UFont* Font = GEngine->GetSmallFont();

    Canvas->DrawText(Font, TEXT("LA DERNIERE ROUTE - Prototype Unreal"), 20, 20, FLinearColor::White);
    Canvas->DrawText(Font, WeaponStatus, 20, 45, FLinearColor::White);
    Canvas->DrawText(Font, FString::Printf(TEXT("Points d'amelioration : %d"), Character->GetUpgradePoints()), 20, 70, FLinearColor::White);
    Canvas->DrawText(Font, TEXT("Objectif : detruire les 4 nids, puis Gorgath"), 20, 95, FLinearColor::White);
    Canvas->DrawText(Font, TEXT("1/2/3 armes | Clic tirer | R recharger | U ameliorer"), 20, 120, FLinearColor::White);
    Canvas->DrawText(Font, TEXT("+"), Canvas->GetSizeX() / 2 - 5, Canvas->GetSizeY() / 2 - 10, FLinearColor::White);
}
