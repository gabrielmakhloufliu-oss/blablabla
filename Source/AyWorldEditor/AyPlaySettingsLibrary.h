#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AyPlaySettingsLibrary.generated.h"

UCLASS()
class AYWORLDEDITOR_API UAyPlaySettingsLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Editor")
	static void SetPlayInNewWindow();

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Editor")
	static FString DescribePlaySettings();
};
