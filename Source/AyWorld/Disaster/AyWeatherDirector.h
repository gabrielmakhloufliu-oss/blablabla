#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Disaster/AyDisasterTypes.h"
#include "AyWeatherDirector.generated.h"

class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UVolumetricCloudComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UAudioComponent;

UCLASS(NotBlueprintable, NotPlaceable)
class AYWORLD_API AAyWeatherDirector : public AActor
{
	GENERATED_BODY()

public:
	AAyWeatherDirector();

	static AAyWeatherDirector* Get(const UObject* WorldContext);

	UFUNCTION(BlueprintCallable, Category="AyWorld|Weather")
	void SetWeather(EAyWeather InWeather);

	UFUNCTION(BlueprintPure, Category="AyWorld|Weather")
	EAyWeather GetWeather() const { return Weather; }

	UFUNCTION(BlueprintCallable, Category="AyWorld|Weather")
	void SetHour(float InHour);

	UFUNCTION(BlueprintPure, Category="AyWorld|Weather")
	float GetHour() const { return Hour; }

	void Flash(float Strength);

	void AddHaze(float Amount);
	void SetSmokeHaze(float Amount) { SmokeHaze = FMath::Clamp(Amount, 0.f, 1.f); }

	UPROPERTY(EditAnywhere, Category="AyWorld|Weather")
	float NoonElevation = 58.f;

	UPROPERTY(EditAnywhere, Category="AyWorld|Weather")
	float NightExposureEV = 2.3f;

	UPROPERTY(EditAnywhere, Category="AyWorld|Weather")
	float OvercastExposureEV = 1.2f;

	UPROPERTY(EditAnywhere, Category="AyWorld|Weather")
	TArray<FName> CloudCoverParams;

	UPROPERTY(EditAnywhere, Category="AyWorld|Weather")
	TArray<FName> CloudDensityParams;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	struct FMix
	{
		float Sun = 1.f, Sky = 1.f, Fog = 1.f, FogDark = 0.f, Cover = 0.f, Rain = 0.f, Snow = 0.f, Storm = 0.f;
	};
	static FMix Target(EAyWeather W);
	void FindSky();
	void ApplySun();
	void ApplyMix(float Dt);
	void UpdatePrecipitation(float Dt);
	void UpdateStorm(float Dt);
	UStaticMeshComponent* MakeShell(const TCHAR* MaterialName, float Radius, float Height, float Tiling, float Speed, TObjectPtr<UMaterialInstanceDynamic>& OutMID);

	UPROPERTY(Transient) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(Transient) TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY(Transient) TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(Transient) TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(Transient) TObjectPtr<UVolumetricCloudComponent> Cloud;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CloudMID;
	UPROPERTY(Transient) TObjectPtr<class APostProcessVolume> PostVolume;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> RainShells;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> SnowShells;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> RainMIDs;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> SnowMIDs;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> RainAudio;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> StormAudio;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> SnowAudio;

	EAyWeather Weather = EAyWeather::Clear;
	FMix Mix;
	float Hour = 16.f;
	float BaseHour = 16.f;
	float BaseYaw = 0.f;
	float BaseSunIntensity = 10.f;
	float BaseSkyIntensity = 1.f;
	float BaseFogDensity = 0.02f;
	FLinearColor BaseFogColor = FLinearColor::White;
	float BaseExposureBias = 0.f;
	float BaseCover = -1.f;
	FName CoverParam = NAME_None;
	float BaseDensity = -1.f;
	FName DensityParam = NAME_None;
	float FlashLevel = 0.f;
	float Haze = 0.f;
	float SmokeHaze = 0.f;
	float SmokeHazeNow = 0.f;
	FName StormParam = NAME_None;
	float Shelter = 0.f;
	float ShelterCheck = 0.f;
	float NextBolt = 8.f;
	bool bSkyFound = false;
};
