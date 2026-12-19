#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "AyWorldPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;
class UAyPauseMenuWidget;
class UAyWorldMapWidget;
class UAyCraftScreen;
class UAyManualScreen;
class AAyWorkbench;
class UAyDisasterScreen;
class UAyWelcomeWidget;

UCLASS(abstract, config="Game")
class AYWORLD_API AAyWorldPlayerController : public APlayerController
{
	GENERATED_BODY()

public:

	AAyWorldPlayerController();

	UFUNCTION(BlueprintCallable, Category = "AyWorld|UI")
	void QuitGame();

	UFUNCTION(BlueprintCallable, Category = "AyWorld|UI")
	void TogglePauseMenu();

	UFUNCTION(BlueprintCallable, Category = "AyWorld|UI")
	void OpenPauseMenu();

	UFUNCTION(BlueprintCallable, Category = "AyWorld|UI")
	void ClosePauseMenu();

	UFUNCTION(BlueprintPure, Category = "AyWorld|UI")
	bool IsPauseMenuOpen() const { return PauseMenuWidget != nullptr; }

	UFUNCTION(BlueprintCallable, Category = "AyWorld|UI")
	void OpenWelcome();

	void StartFromWelcome();
	void CloseWelcome();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|UI")
	TSubclassOf<UAyWelcomeWidget> WelcomeWidgetClass;

	UFUNCTION(BlueprintCallable, Category = "AyWorld|UI")
	void ToggleWorldMap();

	void CloseWorldMap();

	void ResetWorld();

	UFUNCTION(Exec)
	void AyResetWorld() { ResetWorld(); }

	void ToggleCraftScreen();
	void OpenCraftScreen(AAyWorkbench* Workbench);
	void CloseCraftScreen();
	bool IsCraftScreenOpen() const { return CraftScreen != nullptr; }

	void OpenManual();
	void CloseManual();

	void ToggleDisasterScreen();
	void OpenDisasterScreen();
	void CloseDisasterScreen();
	bool IsDisasterScreenOpen() const { return DisasterScreen != nullptr; }

	UFUNCTION(Exec) void AyDisaster(int32 Kind);
	UFUNCTION(Exec) void AyWeather(int32 Kind);
	UFUNCTION(Exec) void AyHour(float Hour);
	UFUNCTION(Exec) void AyLaser(int32 bFire);
	UFUNCTION(Exec) void AyCalm();
	UFUNCTION(Exec) void AyRepairTerrain();
	UFUNCTION(Exec) void AyFireTest();
	UFUNCTION(Exec) void AyDisasterUI() { OpenDisasterScreen(); }

	void SetHUDHidden(bool bHideHUD);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|UI")
	TSubclassOf<UAyWorldMapWidget> WorldMapWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|UI")
	TObjectPtr<class USoundBase> MapOpenSound;

	UFUNCTION(Exec)
	void AyRevealMap();

	UFUNCTION(Exec)
	void AyMapClick(float U, float V);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|UI")
	TSubclassOf<UUserWidget> HUDWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|UI")
	TSubclassOf<UAyPauseMenuWidget> PauseMenuWidgetClass;

protected:
	UPROPERTY() TObjectPtr<UUserWidget> HUDWidget;
	UPROPERTY() TObjectPtr<UAyPauseMenuWidget> PauseMenuWidget;
	UPROPERTY() TObjectPtr<UAyWelcomeWidget> WelcomeWidget;
	UPROPERTY() TObjectPtr<UAyWorldMapWidget> WorldMapWidget;
	UPROPERTY() TObjectPtr<UAyCraftScreen> CraftScreen;
	UPROPERTY() TObjectPtr<UAyManualScreen> ManualScreen;
	UPROPERTY() TObjectPtr<UAyDisasterScreen> DisasterScreen;
	void LaserPressed();
	void LaserReleased();
	FTimerHandle PIEFullscreenTimer;

protected:

	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	virtual void BeginPlay() override;

	virtual void SetupInputComponent() override;

	bool ShouldUseTouchControls() const;
};
