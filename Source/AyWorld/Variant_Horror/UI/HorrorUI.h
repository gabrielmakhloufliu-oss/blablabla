#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HorrorUI.generated.h"

class AHorrorCharacter;

UCLASS(abstract)
class AYWORLD_API UHorrorUI : public UUserWidget
{
	GENERATED_BODY()

public:

	void SetupCharacter(AHorrorCharacter* HorrorCharacter);

	UFUNCTION()
	void OnSprintMeterUpdated(float Percent);

	UFUNCTION()
	void OnSprintStateChanged(bool bSprinting);

protected:

	UFUNCTION(BlueprintImplementableEvent, Category="Horror", meta = (DisplayName = "Sprint Meter Updated"))
	void BP_SprintMeterUpdated(float Percent);

	UFUNCTION(BlueprintImplementableEvent, Category="Horror", meta = (DisplayName = "Sprint State Changed"))
	void BP_SprintStateChanged(bool bSprinting);
};
