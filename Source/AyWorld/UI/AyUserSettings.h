#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "AyUserSettings.generated.h"

UCLASS(config = GameUserSettings)
class AYWORLD_API UAyUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, BlueprintReadWrite, Category = "AyWorld") float MouseSensitivity = 1.f;
	UPROPERTY(Config, BlueprintReadWrite, Category = "AyWorld") float FieldOfView = 85.f;
	UPROPERTY(Config, BlueprintReadWrite, Category = "AyWorld") bool bHeadBob = true;
	UPROPERTY(Config, BlueprintReadWrite, Category = "AyWorld") float MasterVolume = 1.f;

	UFUNCTION(BlueprintPure, Category = "AyWorld|Settings")
	static UAyUserSettings* GetAySettings();

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Settings")
	void ApplyAySettings(UObject* WorldContextObject);
};
