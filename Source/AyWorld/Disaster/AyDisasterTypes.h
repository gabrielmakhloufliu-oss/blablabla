#pragma once

#include "CoreMinimal.h"
#include "AyDisasterTypes.generated.h"

class UStaticMesh;
class UMaterialInterface;
class USoundBase;

UENUM(BlueprintType)
enum class EAyWeather : uint8
{
	Clear,
	Rain,
	Snow,
	Storm
};

UENUM(BlueprintType)
enum class EAyDisaster : uint8
{
	None,
	Tornado,
	Meteor,
	Lightning,
	Tsunami
};

namespace AyFX
{
	AYWORLD_API UStaticMesh* Mesh(const TCHAR* Name);
	AYWORLD_API UMaterialInterface* Material(const TCHAR* Name);
	AYWORLD_API USoundBase* Sound(const TCHAR* Name);
	AYWORLD_API UStaticMesh* Shape(const TCHAR* Name);

	inline bool IsHiddenScale(const FVector& Scale) { return Scale.GetAbsMax() < 0.01f; }

	AYWORLD_API void PlayDistant(UObject* WorldContext, USoundBase* Sound, const FVector& At, float Volume, float FullRange, float SilentRange, bool bDelay);
}
