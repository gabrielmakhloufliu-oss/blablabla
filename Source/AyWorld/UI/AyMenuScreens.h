#pragma once

#include "CoreMinimal.h"
#include "UI/AyMenuWidget.h"
#include "AyMenuScreens.generated.h"

class USlider;
class UCheckBox;
class UComboBoxString;
class UTextBlock;
class UBackgroundBlur;
class USoundBase;

UCLASS(Abstract)
class AYWORLD_API UAyOptionsWidget : public UAyMenuWidget
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UAyMenuWidget> ParentMenu;

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Menu")
	void CloseOptions();

protected:
	virtual void NativeConstruct() override;
	virtual void OnMenuButton(FName ButtonName) override;
	virtual void OnBack() override { CloseOptions(); }

private:
	UFUNCTION() void OnSensitivityChanged(float Value);
	UFUNCTION() void OnFOVChanged(float Value);
	UFUNCTION() void OnVolumeChanged(float Value);
	UFUNCTION() void OnHeadBobChanged(bool bChecked);
	UFUNCTION() void OnQualityChanged(FString Item, ESelectInfo::Type SelectionType);
	void RefreshLabels();

	UPROPERTY() TObjectPtr<USlider> SldSensitivity;
	UPROPERTY() TObjectPtr<USlider> SldFOV;
	UPROPERTY() TObjectPtr<USlider> SldVolume;
	UPROPERTY() TObjectPtr<UCheckBox> ChkHeadBob;
	UPROPERTY() TObjectPtr<UComboBoxString> CmbQuality;
};

UCLASS(Abstract)
class AYWORLD_API UAyMainMenuWidget : public UAyMenuWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Menu")
	TSubclassOf<UAyOptionsWidget> OptionsWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Menu")
	FName WorldLevelName = TEXT("L_World");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Menu")
	FName TitleLevelName = TEXT("L_Title");

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Menu")
	void OpenOptions();

protected:
	UPROPERTY() TObjectPtr<UAyOptionsWidget> OptionsWidget;
};

UCLASS(Abstract)
class AYWORLD_API UAyTitleScreenWidget : public UAyMainMenuWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void OnMenuButton(FName ButtonName) override;
};

UCLASS(Abstract)
class AYWORLD_API UAyWelcomeWidget : public UAyMainMenuWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Welcome")
	TObjectPtr<class UMediaPlayer> Player;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Welcome")
	TObjectPtr<class UMediaSource> Trailer;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Welcome")
	TObjectPtr<USoundBase> Music;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Welcome")
	float MusicVolume = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Welcome")
	float PlayFadeDuration = 1.2f;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void OnMenuButton(FName ButtonName) override;

private:
	UPROPERTY() TObjectPtr<class UAudioComponent> MusicComponent;
};

UCLASS(Abstract)
class AYWORLD_API UAyPauseMenuWidget : public UAyMainMenuWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Menu")
	float BlurStrength = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AyWorld|Menu")
	float BlurDuration = 0.25f;

	UFUNCTION(BlueprintCallable, Category = "AyWorld|Menu")
	void Resume();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void OnMenuButton(FName ButtonName) override;
	virtual void OnBack() override { Resume(); }

private:

	virtual void NativeOnInitialized() override;
	void AddResetButton();

	UPROPERTY() TObjectPtr<UBackgroundBlur> Blur;
	UPROPERTY() TObjectPtr<UTextBlock> ResetText;
	float BlurTime = 0.f;
	float ResetArmedAt = -100.f;
};
