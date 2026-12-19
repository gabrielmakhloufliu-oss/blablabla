#include "Disaster/AyWeatherDirector.h"
#include "Disaster/AyLightning.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/VolumetricCloudComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Engine/PostProcessVolume.h"
#include "AyWorld.h"

AAyWeatherDirector::AAyWeatherDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
	CloudCoverParams = { TEXT("Cloud_GlobalCoverage"), TEXT("Cloud Coverage"), TEXT("Coverage") };
	CloudDensityParams = { TEXT("Cloud_GlobalDensity"), TEXT("Density") };
}

AAyWeatherDirector* AAyWeatherDirector::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AAyWeatherDirector> It(World); It; ++It)
	{
		return *It;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	return World->SpawnActor<AAyWeatherDirector>(AAyWeatherDirector::StaticClass(), FTransform::Identity, P);
}

UStaticMeshComponent* AAyWeatherDirector::MakeShell(const TCHAR* MaterialName, float Radius, float Height, float Tiling, float Speed, TObjectPtr<UMaterialInstanceDynamic>& OutMID)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(AyFX::Mesh(TEXT("SM_PrecipShell")));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->bAffectDistanceFieldLighting = false;
	C->SetupAttachment(RootComponent);
	C->SetRelativeLocation(FVector(0.f, 0.f, -Height * 0.35f));
	C->SetRelativeScale3D(FVector(Radius / 100.f, Radius / 100.f, Height / 100.f));
	C->SetBoundsScale(4.f);
	C->RegisterComponent();
	OutMID = UMaterialInstanceDynamic::Create(AyFX::Material(MaterialName), this);
	if (OutMID)
	{
		OutMID->SetScalarParameterValue(TEXT("TilingU"), FMath::Max(1.f, FMath::RoundToFloat(Radius * 2.f * PI / Tiling)));
		OutMID->SetScalarParameterValue(TEXT("TilingV"), Height / Tiling);
		OutMID->SetScalarParameterValue(TEXT("Speed"), Speed / Tiling);
		OutMID->SetScalarParameterValue(TEXT("Amount"), 0.f);
		C->SetMaterial(0, OutMID);
	}
	C->SetVisibility(false);
	return C;
}

void AAyWeatherDirector::BeginPlay()
{
	Super::BeginPlay();
	FindSky();
	const float Radii[3] = { 500.f, 1300.f, 3200.f };
	const float Heights[3] = { 2600.f, 4000.f, 7000.f };
	for (int32 i = 0; i < 3; ++i)
	{
		TObjectPtr<UMaterialInstanceDynamic> M;
		RainShells.Add(MakeShell(TEXT("M_Rain"), Radii[i], Heights[i], 250.f * (1.f + i * 0.6f), 900.f, M));
		RainMIDs.Add(M);
		SnowShells.Add(MakeShell(TEXT("M_Snow"), Radii[i], Heights[i], 300.f * (1.f + i * 0.6f), 110.f, M));
		SnowMIDs.Add(M);
	}
	auto MakeLoop = [this](const TCHAR* Name)
	{
		UAudioComponent* A = NewObject<UAudioComponent>(this);
		A->SetSound(AyFX::Sound(Name));
		A->bAutoActivate = false;
		A->bIsUISound = false;
		A->bAllowSpatialization = false;
		A->SetupAttachment(RootComponent);
		A->RegisterComponent();
		A->SetVolumeMultiplier(0.f);
		return A;
	};
	RainAudio = MakeLoop(TEXT("S_Rain_Loop"));
	StormAudio = MakeLoop(TEXT("S_Storm_Loop"));
	SnowAudio = MakeLoop(TEXT("S_SnowWind_Loop"));
	Mix = Target(Weather);
}

void AAyWeatherDirector::FindSky()
{
	UWorld* World = GetWorld();
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (L && L->IsUsedAsAtmosphereSunLight() && L->GetAtmosphereSunLightIndex() == 0 && L->IsVisible())
		{
			Sun = L;
			break;
		}
	}
	for (TActorIterator<ASkyLight> It(World); It; ++It) { SkyLight = It->GetLightComponent(); break; }
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It) { Fog = It->GetComponent(); break; }
	for (TObjectIterator<UVolumetricCloudComponent> It; It; ++It)
	{
		if (It->GetWorld() == World && It->IsRegistered()) { Cloud = *It; break; }
	}
	bSkyFound = Sun != nullptr;
	if (!Sun)
	{
		UE_LOG(LogAyWorld, Warning, TEXT("Météo : aucun soleil (DirectionalLight atmosphérique) dans la carte"));
		return;
	}
	Sun->SetMobility(EComponentMobility::Movable);
	BaseSunIntensity = Sun->Intensity;
	const FRotator R = Sun->GetComponentRotation();
	const float Elev = FMath::Clamp(-R.Pitch, -NoonElevation + 0.1f, NoonElevation - 0.1f);
	BaseHour = 18.f - 12.f / PI * FMath::Asin(Elev / NoonElevation);
	BaseYaw = R.Yaw;
	Hour = BaseHour;
	if (SkyLight) { BaseSkyIntensity = SkyLight->Intensity; }
	for (TActorIterator<APostProcessVolume> It(World); It; ++It)
	{
		if (It->bUnbound) { PostVolume = *It; BaseExposureBias = It->Settings.AutoExposureBias; break; }
	}
	if (Fog)
	{
		BaseFogDensity = Fog->FogDensity;
		BaseFogColor = Fog->FogInscatteringLuminance;
	}
	if (Cloud && Cloud->GetMaterial())
	{
		CloudMID = UMaterialInstanceDynamic::Create(Cloud->GetMaterial(), this);
		Cloud->SetMaterial(CloudMID);
		for (const FName& N : CloudCoverParams)
		{
			float V;
			if (CloudMID->GetScalarParameterValue(FHashedMaterialParameterInfo(N), V))
			{
				CoverParam = N;
				BaseCover = V;
				break;
			}
		}
		for (const FName& N : CloudDensityParams)
		{
			float V;
			if (CloudMID->GetScalarParameterValue(FHashedMaterialParameterInfo(N), V))
			{
				DensityParam = N;
				BaseDensity = V;
				break;
			}
		}
		float StormV;
		if (CloudMID->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("StormClouds")), StormV)) { StormParam = TEXT("StormClouds"); }
		UE_LOG(LogAyWorld, Log, TEXT("Météo : nuages %s, couverture %s=%.2f, densité %s=%.2f"), *GetNameSafe(Cloud->GetMaterial()),
			*CoverParam.ToString(), BaseCover, *DensityParam.ToString(), BaseDensity);
	}
	Moon = NewObject<UDirectionalLightComponent>(this);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetupAttachment(RootComponent);
	Moon->SetAbsolute(true, true, true);
	Moon->SetIntensity(0.f);
	Moon->SetLightColor(FLinearColor(0.55f, 0.68f, 1.f));
	Moon->SetAtmosphereSunLight(true);
	Moon->SetAtmosphereSunLightIndex(1);
	Moon->SetCastShadows(true);
	Moon->SetDynamicShadowCascades(2);
	Moon->RegisterComponent();
	UE_LOG(LogAyWorld, Log, TEXT("Météo : soleil %.1f lux, heure de départ %.1f h"), BaseSunIntensity, BaseHour);
}

void AAyWeatherDirector::SetWeather(EAyWeather InWeather)
{
	Weather = InWeather;
	NextBolt = FMath::FRandRange(3.f, 7.f);
}

void AAyWeatherDirector::SetHour(float InHour)
{
	Hour = FMath::Fmod(FMath::Max(InHour, 0.f), 24.f);
}

void AAyWeatherDirector::Flash(float Strength)
{
	FlashLevel = FMath::Max(FlashLevel, Strength);
}

void AAyWeatherDirector::AddHaze(float Amount)
{
	Haze = FMath::Clamp(Haze + Amount, 0.f, 1.f);
}

AAyWeatherDirector::FMix AAyWeatherDirector::Target(EAyWeather W)
{
	FMix M;
	switch (W)
	{
	case EAyWeather::Rain:  M.Sun = 0.22f; M.Sky = 0.55f; M.Fog = 2.4f; M.FogDark = 0.45f; M.Cover = 0.85f; M.Rain = 1.f; break;
	case EAyWeather::Snow:  M.Sun = 0.3f; M.Sky = 0.8f; M.Fog = 3.2f; M.FogDark = 0.05f; M.Cover = 0.8f; M.Snow = 1.f; break;
	case EAyWeather::Storm: M.Sun = 0.05f; M.Sky = 0.3f; M.Fog = 3.6f; M.FogDark = 0.75f; M.Cover = 1.f; M.Rain = 1.6f; M.Storm = 1.f; break;
	default: break;
	}
	return M;
}

void AAyWeatherDirector::ApplySun()
{
	if (!Sun)
	{
		return;
	}
	const float Elev = NoonElevation * FMath::Sin(PI * (Hour - 6.f) / 12.f);
	const float Yaw = BaseYaw + (Hour - BaseHour) * 15.f;
	Sun->SetWorldRotation(FRotator(-Elev, Yaw, 0.f));
	const float Day = FMath::SmoothStep(-6.f, 3.f, Elev);
	Sun->SetIntensity(BaseSunIntensity * Mix.Sun * FMath::Max(Day, 0.001f));
	Sun->SetVisibility(Elev > -8.f);
	if (Moon)
	{
		const float Night = 1.f - FMath::SmoothStep(-8.f, 2.f, Elev);
		const float MoonElev = FMath::Clamp(-Elev, 25.f, 55.f);
		Moon->SetWorldRotation(FRotator(-MoonElev, Yaw + 180.f, 0.f));
		Moon->SetIntensity(BaseSunIntensity * 0.008f * Night * FMath::Lerp(1.f, 0.25f, Mix.Cover));
		Moon->SetVisibility(Night > 0.01f);
	}
}

void AAyWeatherDirector::ApplyMix(float Dt)
{
	const FMix T = Target(Weather);
	const float K = 1.f - FMath::Exp(-Dt * 0.6f);
	auto Blend = [K](float& V, float To) { V += (To - V) * K; };
	Blend(Mix.Sun, T.Sun); Blend(Mix.Sky, T.Sky); Blend(Mix.Fog, T.Fog); Blend(Mix.FogDark, T.FogDark);
	Blend(Mix.Cover, T.Cover); Blend(Mix.Rain, T.Rain); Blend(Mix.Snow, T.Snow); Blend(Mix.Storm, T.Storm);
	FlashLevel = FMath::Max(0.f, FlashLevel - Dt * 4.f);
	Haze = FMath::Max(0.f, Haze - Dt * 0.004f);
	SmokeHazeNow = FMath::FInterpTo(SmokeHazeNow, SmokeHaze, Dt, 0.15f);

	const float Elev = NoonElevation * FMath::Sin(PI * (Hour - 6.f) / 12.f);
	const float Day = FMath::SmoothStep(-10.f, 4.f, Elev);
	if (PostVolume)
	{
		PostVolume->Settings.bOverride_AutoExposureBias = true;
		PostVolume->Settings.AutoExposureBias = BaseExposureBias + NightExposureEV * (1.f - Day) + OvercastExposureEV * FMath::Clamp(1.f - Mix.Sun, 0.f, 1.f) * Day;
	}
	if (SkyLight)
	{
		SkyLight->SetIntensity(BaseSkyIntensity * (Mix.Sky * FMath::Lerp(0.35f, 1.f, Day) + FlashLevel * 2.5f));
	}
	if (Fog)
	{
		Fog->SetFogDensity(BaseFogDensity * (Mix.Fog + Haze * 1.5f + SmokeHazeNow * 1.2f));
		const FLinearColor Dark(0.16f, 0.19f, 0.23f);
		FLinearColor C = FMath::Lerp(BaseFogColor, Dark, Mix.FogDark);
		C = FMath::Lerp(C, FLinearColor(0.32f, 0.3f, 0.27f), FMath::Min(Haze + SmokeHazeNow, 1.f) * 0.5f);
		C *= FMath::Lerp(0.08f, 1.f, Day);
		C += FLinearColor(0.7f, 0.75f, 1.f) * FlashLevel * 0.5f;
		Fog->SetFogInscatteringColor(C);
	}
	if (CloudMID)
	{
		if (CoverParam != NAME_None)
		{
			CloudMID->SetScalarParameterValue(CoverParam, FMath::Lerp(BaseCover, FMath::Max(BaseCover, 1.f), Mix.Cover));
		}
		if (DensityParam != NAME_None)
		{
			CloudMID->SetScalarParameterValue(DensityParam, BaseDensity * FMath::Lerp(1.f, 2.5f, Mix.Cover));
		}
		if (StormParam != NAME_None)
		{
			CloudMID->SetScalarParameterValue(StormParam, Mix.Storm);
		}
	}
}

void AAyWeatherDirector::UpdatePrecipitation(float Dt)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	SetActorLocation(Cam);
	ShelterCheck -= Dt;
	static float ShelterTarget = 0.f;
	if (ShelterCheck <= 0.f)
	{
		ShelterCheck = 0.3f;
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(AyWeatherShelter), false, PC->GetPawn());
		ShelterTarget = GetWorld()->LineTraceSingleByChannel(Hit, Cam, Cam + FVector(0.f, 0.f, 4000.f), ECC_Visibility, Q) ? 1.f : 0.f;
	}
	Shelter += (ShelterTarget - Shelter) * (1.f - FMath::Exp(-Dt * 3.f));
	const float Elev = NoonElevation * FMath::Sin(PI * (Hour - 6.f) / 12.f);
	const float Light = FMath::Lerp(0.05f, 1.f, FMath::SmoothStep(-8.f, 6.f, Elev)) * FMath::Lerp(1.f, 0.45f, Mix.Storm) + FlashLevel * 4.f;
	const float Open = 1.f - Shelter;
	for (int32 i = 0; i < 3; ++i)
	{
		const float R = Mix.Rain * Open, S = Mix.Snow * Open;
		if (RainMIDs[i]) { RainMIDs[i]->SetScalarParameterValue(TEXT("Amount"), R); RainMIDs[i]->SetScalarParameterValue(TEXT("Light"), Light); }
		if (SnowMIDs[i]) { SnowMIDs[i]->SetScalarParameterValue(TEXT("Amount"), S); SnowMIDs[i]->SetScalarParameterValue(TEXT("Light"), Light); }
		if (RainShells[i]) { RainShells[i]->SetVisibility(R > 0.01f); }
		if (SnowShells[i]) { SnowShells[i]->SetVisibility(S > 0.01f); }
	}
	auto Loop = [](UAudioComponent* A, float V)
	{
		if (!A) { return; }
		if (V > 0.01f && !A->IsPlaying()) { A->Play(FMath::FRandRange(0.f, 5.f)); }
		A->SetVolumeMultiplier(V);
		if (V <= 0.01f && A->IsPlaying()) { A->Stop(); }
	};
	const float Muffle = FMath::Lerp(1.f, 0.35f, Shelter);
	Loop(RainAudio, FMath::Clamp(Mix.Rain - Mix.Storm, 0.f, 1.f) * 0.7f * Muffle);
	Loop(StormAudio, Mix.Storm * 0.85f * Muffle);
	Loop(SnowAudio, Mix.Snow * 0.5f * Muffle);
}

void AAyWeatherDirector::UpdateStorm(float Dt)
{
	if (Mix.Storm < 0.5f)
	{
		return;
	}
	NextBolt -= Dt;
	if (NextBolt > 0.f)
	{
		return;
	}
	NextBolt = FMath::FRandRange(4.f, 13.f);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->GetPawn())
	{
		return;
	}
	const FVector P = PC->GetPawn()->GetActorLocation();
	const float A = FMath::FRandRange(0.f, 2.f * PI), D = FMath::FRandRange(50000.f, 220000.f);
	const FVector XY = P + FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, 0.f);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(AyStormBolt), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, XY + FVector(0, 0, 300000.f), XY - FVector(0, 0, 300000.f), ECC_Visibility, Q))
	{
		AAyLightning::Strike(GetWorld(), Hit.ImpactPoint, false, 1.f);
	}
	else
	{
		Flash(0.6f);
	}
}

void AAyWeatherDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bSkyFound)
	{
		return;
	}
	ApplyMix(DeltaSeconds);
	ApplySun();
	UpdatePrecipitation(DeltaSeconds);
	UpdateStorm(DeltaSeconds);
}
