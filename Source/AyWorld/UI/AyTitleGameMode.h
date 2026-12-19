#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Camera/CameraActor.h"
#include "AyTitleGameMode.generated.h"

class UUserWidget;

UCLASS()
class AYWORLD_API AAyTitleCamera : public ACameraActor
{
	GENERATED_BODY()

public:
	AAyTitleCamera();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Title") FVector StartLocation = FVector(131390.f, 181440.f, 14300.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Title") FRotator StartRotation = FRotator(-7.f, -92.f, 0.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Title") FVector EndLocation = FVector(128500.f, 172000.f, 14100.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Title") FRotator EndRotation = FRotator(-6.f, -84.f, 0.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Title") float Duration = 75.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Title") float FieldOfView = 60.f;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	float Elapsed = 0.f;
};

UCLASS()
class AYWORLD_API AAyTitleGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AAyTitleGameMode();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Title")
	TSubclassOf<UUserWidget> TitleWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Title")
	TSubclassOf<AAyTitleCamera> TitleCameraClass;

protected:
	virtual void BeginPlay() override;

	UPROPERTY() TObjectPtr<AAyTitleCamera> TitleCamera;
	UPROPERTY() TObjectPtr<UUserWidget> TitleWidget;
	FTimerHandle ViewTargetTimer;
	void EnsureViewTarget();
};
