#include "Disaster/AyDisasterTypes.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

namespace
{
	template <typename T>
	T* LoadCached(TMap<FString, TWeakObjectPtr<T>>& Cache, const FString& Path)
	{
		if (TWeakObjectPtr<T>* Found = Cache.Find(Path))
		{
			if (Found->IsValid())
			{
				return Found->Get();
			}
		}
		T* Obj = LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Obj)
		{
			Obj->AddToRoot();
		}
		Cache.Add(Path, Obj);
		return Obj;
	}
}

UStaticMesh* AyFX::Mesh(const TCHAR* Name)
{
	static TMap<FString, TWeakObjectPtr<UStaticMesh>> Cache;
	return LoadCached(Cache, FString::Printf(TEXT("/Game/VFX/Disaster/%s.%s"), Name, Name));
}

UMaterialInterface* AyFX::Material(const TCHAR* Name)
{
	static TMap<FString, TWeakObjectPtr<UMaterialInterface>> Cache;
	return LoadCached(Cache, FString::Printf(TEXT("/Game/VFX/Disaster/%s.%s"), Name, Name));
}

USoundBase* AyFX::Sound(const TCHAR* Name)
{
	static TMap<FString, TWeakObjectPtr<USoundBase>> Cache;
	return LoadCached(Cache, FString::Printf(TEXT("/Game/Audio/Disaster/%s.%s"), Name, Name));
}

UStaticMesh* AyFX::Shape(const TCHAR* Name)
{
	static TMap<FString, TWeakObjectPtr<UStaticMesh>> Cache;
	return LoadCached(Cache, FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name));
}

void AyFX::PlayDistant(UObject* WorldContext, USoundBase* Sound, const FVector& At, float Volume, float FullRange, float SilentRange, bool bDelay)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || !Sound)
	{
		return;
	}
	APlayerController* PC = World->GetFirstPlayerController();
	FVector Ear = At;
	if (PC && PC->PlayerCameraManager)
	{
		Ear = PC->PlayerCameraManager->GetCameraLocation();
	}
	const float Dist = FVector::Distance(Ear, At);
	const float V = Volume * FMath::GetMappedRangeValueClamped(FVector2D(FullRange, SilentRange), FVector2D(1.f, 0.f), Dist);
	if (V < 0.02f)
	{
		return;
	}
	const float Pitch = FMath::GetMappedRangeValueClamped(FVector2D(FullRange, SilentRange), FVector2D(1.f, 0.82f), Dist);
	const float Delay = bDelay ? Dist / 34300.f : 0.f;
	if (Delay < 0.05f)
	{
		UGameplayStatics::PlaySound2D(WorldContext, Sound, V, Pitch);
		return;
	}
	TWeakObjectPtr<UObject> Weak(WorldContext);
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Weak, Sound, V, Pitch]()
	{
		if (UObject* Ctx = Weak.Get())
		{
			UGameplayStatics::PlaySound2D(Ctx, Sound, V, Pitch);
		}
	}), Delay, false);
}
