#include "UI/AyUserSettings.h"

#include "AyWorldCharacter.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"

UAyUserSettings* UAyUserSettings::GetAySettings()
{
	return GEngine ? Cast<UAyUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void UAyUserSettings::ApplyAySettings(UObject* WorldContextObject)
{
	FApp::SetVolumeMultiplier(FMath::Clamp(MasterVolume, 0.f, 1.f));
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	if (AAyWorldCharacter* Character = Cast<AAyWorldCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)))
	{
		Character->SetCameraFieldOfView(FieldOfView);
		Character->SetHeadBobEnabled(bHeadBob);
		Character->LookSensitivity = MouseSensitivity;
	}
}
