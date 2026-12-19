#pragma once

#include "CoreMinimal.h"
#include "AyWorldCharacter.h"
#include "HorrorCharacter.generated.h"

class USpotLightComponent;
class UInputAction;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUpdateSprintMeterDelegate, float, Percentage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSprintStateChangedDelegate, bool, bSprinting);

UCLASS(abstract)
class AYWORLD_API AHorrorCharacter : public AAyWorldCharacter
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpotLightComponent* SpotLight;

protected:

	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* SprintAction;

	bool bSprinting = false;

	bool bRecovering = false;

	UPROPERTY(EditAnywhere, Category="Walk")
	float WalkSpeed = 250.0f;

	UPROPERTY(EditAnywhere, Category="Sprint", meta = (ClampMin = 0, ClampMax = 1, Units = "s"))
	float SprintFixedTickTime = 0.03333f;

	float SprintMeter = 0.0f;

	UPROPERTY(EditAnywhere, Category="Sprint", meta = (ClampMin = 0, ClampMax = 10, Units = "s"))
	float SprintTime = 3.0f;

	UPROPERTY(EditAnywhere, Category="Sprint", meta = (ClampMin = 0, ClampMax = 10, Units = "cm/s"))
	float SprintSpeed = 600.0f;

	UPROPERTY(EditAnywhere, Category="Recovery", meta = (ClampMin = 0, ClampMax = 10, Units = "cm/s"))
	float RecoveringWalkSpeed = 150.0f;

	UPROPERTY(EditAnywhere, Category="Recovery", meta = (ClampMin = 0, ClampMax = 10, Units = "s"))
	float RecoveryTime = 0.0f;

	FTimerHandle SprintTimer;

public:

	FUpdateSprintMeterDelegate OnSprintMeterUpdated;

	FSprintStateChangedDelegate OnSprintStateChanged;

protected:

	AHorrorCharacter();

	virtual void BeginPlay() override;

	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

protected:

	UFUNCTION(BlueprintCallable, Category = "Input")
	void DoStartSprint();

	UFUNCTION(BlueprintCallable, Category="Input")
	void DoEndSprint();

	void SprintFixedTick();
};
