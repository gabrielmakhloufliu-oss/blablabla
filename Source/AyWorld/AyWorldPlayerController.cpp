#include "AyWorldPlayerController.h"
#include "UI/AyCraftScreen.h"
#include "UI/AyManualScreen.h"
#include "UI/AyDisasterScreen.h"
#include "Disaster/AyDisasterDirector.h"
#include "Disaster/AyWeatherDirector.h"
#include "Build/AyWorkbench.h"
#include "Build/AyCraftComponent.h"
#include "Build/AyCraftSave.h"
#include "UI/AyWorldMap.h"
#include "AyWorldCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "AyWorldCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "AyWorld.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "UI/AyMenuScreens.h"
#include "UI/AyUserSettings.h"
#include "Components/InputComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SWindow.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarAyWelcome(TEXT("ay.Welcome"), 1,
	TEXT("Écran d'accueil (trailer) au lancement de la carte : 1 oui, 0 non (scripts de capture)."));
#include "Widgets/SViewport.h"
#include "Framework/Application/SlateApplication.h"
#include "TimerManager.h"

AAyWorldPlayerController::AAyWorldPlayerController()
{
	PlayerCameraManagerClass = AAyWorldCameraManager::StaticClass();
}

void AAyWorldPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalPlayerController())
	{
		if (HUDWidgetClass)
		{
			HUDWidget = CreateWidget<UUserWidget>(this, HUDWidgetClass);
			if (HUDWidget) { HUDWidget->AddToViewport(0); }
		}
		FInputModeGameOnly GameOnly;
		SetInputMode(GameOnly);
		bShowMouseCursor = false;
		if (UAyUserSettings* S = UAyUserSettings::GetAySettings()) { S->ApplyAySettings(this); }
		AAyWeatherDirector::Get(this);
		AAyDisasterDirector::Get(this);

		const AGameModeBase* GM = GetWorld()->GetAuthGameMode();
		if (WelcomeWidgetClass && CVarAyWelcome.GetValueOnGameThread() != 0
			&& !(GM && UGameplayStatics::HasOption(GM->OptionsString, TEXT("NoWelcome"))))
		{
			OpenWelcome();
		}

#if WITH_EDITOR
		if (GetWorld()->WorldType == EWorldType::PIE)
		{
			TSharedRef<int32> Checks = MakeShared<int32>(0);
			GetWorldTimerManager().SetTimer(PIEFullscreenTimer, FTimerDelegate::CreateWeakLambda(this, [this, Checks]()
			{
				UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
				TSharedPtr<SViewport> ViewportWidget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
				TSharedPtr<SWindow> Window = ViewportWidget.IsValid() ? FSlateApplication::Get().FindWidgetWindow(ViewportWidget.ToSharedRef()) : nullptr;
				if (!Window.IsValid() || Window->GetTag() != FName(TEXT("PIEWindow")) || ++(*Checks) > 6)
				{
					GetWorldTimerManager().ClearTimer(PIEFullscreenTimer);
					return;
				}
				if (Window->GetWindowMode() != EWindowMode::WindowedFullscreen && Viewport->Viewport)
				{
					FDisplayMetrics Display;
					FSlateApplication::Get().GetDisplayMetrics(Display);
					FSystemResolution::RequestResolutionChange(Display.PrimaryDisplayWidth, Display.PrimaryDisplayHeight, EWindowMode::WindowedFullscreen);
					Viewport->Viewport->ResizeFrame(Display.PrimaryDisplayWidth, Display.PrimaryDisplayHeight, EWindowMode::WindowedFullscreen);
					UE_LOG(LogAyWorld, Log, TEXT("Fenêtre PIE -> plein écran %dx%d"), Display.PrimaryDisplayWidth, Display.PrimaryDisplayHeight);
				}
			}), 0.5f, true, 0.1f);
		}
#endif
	}

	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogAyWorld, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AAyWorldPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (InputComponent)
	{
		FInputKeyBinding& Esc = InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AAyWorldPlayerController::QuitGame);
		Esc.bExecuteWhenPaused = true;
		FInputKeyBinding& PauseKey = InputComponent->BindKey(EKeys::P, IE_Pressed, this, &AAyWorldPlayerController::TogglePauseMenu);
		PauseKey.bExecuteWhenPaused = true;
		FInputKeyBinding& Pad = InputComponent->BindKey(EKeys::Gamepad_Special_Right, IE_Pressed, this, &AAyWorldPlayerController::TogglePauseMenu);
		Pad.bExecuteWhenPaused = true;
		InputComponent->BindKey(EKeys::M, IE_Pressed, this, &AAyWorldPlayerController::ToggleWorldMap);
		InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &AAyWorldPlayerController::ToggleCraftScreen);
		InputComponent->BindKey(EKeys::I, IE_Pressed, this, &AAyWorldPlayerController::ToggleCraftScreen);
		InputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &AAyWorldPlayerController::ToggleCraftScreen);
		InputComponent->BindKey(EKeys::Gamepad_Special_Left, IE_Pressed, this, &AAyWorldPlayerController::ToggleWorldMap);
		InputComponent->BindKey(EKeys::B, IE_Pressed, this, &AAyWorldPlayerController::ToggleDisasterScreen);
		InputComponent->BindKey(EKeys::Gamepad_DPad_Down, IE_Pressed, this, &AAyWorldPlayerController::ToggleDisasterScreen);
		InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AAyWorldPlayerController::LaserPressed);
		InputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &AAyWorldPlayerController::LaserReleased);
		InputComponent->BindKey(EKeys::Gamepad_LeftTrigger, IE_Pressed, this, &AAyWorldPlayerController::LaserPressed);
		InputComponent->BindKey(EKeys::Gamepad_LeftTrigger, IE_Released, this, &AAyWorldPlayerController::LaserReleased);
	}

	if (IsLocalPlayerController())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}

}

void AAyWorldPlayerController::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void AAyWorldPlayerController::TogglePauseMenu()
{
	if (PauseMenuWidget) { ClosePauseMenu(); } else { OpenPauseMenu(); }
}

void AAyWorldPlayerController::OpenPauseMenu()
{
	if (PauseMenuWidget || !PauseMenuWidgetClass || !IsLocalPlayerController()) { return; }
	PauseMenuWidget = CreateWidget<UAyPauseMenuWidget>(this, PauseMenuWidgetClass);
	if (!PauseMenuWidget) { return; }
	PauseMenuWidget->AddToViewport(20);
	SetPause(true);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(PauseMenuWidget->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	bShowMouseCursor = true;
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::Hidden); }
}

void AAyWorldPlayerController::ClosePauseMenu()
{
	if (!PauseMenuWidget) { return; }
	PauseMenuWidget->RemoveFromParent();
	PauseMenuWidget = nullptr;
	SetPause(false);
	FInputModeGameOnly GameOnly;
	SetInputMode(GameOnly);
	bShowMouseCursor = false;
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::HitTestInvisible); }
}

void AAyWorldPlayerController::OpenWelcome()
{
	if (WelcomeWidget || !WelcomeWidgetClass || !IsLocalPlayerController()) { return; }
	WelcomeWidget = CreateWidget<UAyWelcomeWidget>(this, WelcomeWidgetClass);
	if (!WelcomeWidget) { return; }
	WelcomeWidget->AddToViewport(40);
	SetPause(true);
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::Hidden); }
}

void AAyWorldPlayerController::StartFromWelcome()
{
	SetPause(false);
	FInputModeGameOnly GameOnly;
	SetInputMode(GameOnly);
	bShowMouseCursor = false;
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::HitTestInvisible); }
}

void AAyWorldPlayerController::CloseWelcome()
{
	if (!WelcomeWidget) { return; }
	WelcomeWidget->RemoveFromParent();
	WelcomeWidget = nullptr;
}

void AAyWorldPlayerController::ToggleWorldMap()
{
	if (WorldMapWidget)
	{
		CloseWorldMap();
		return;
	}
	const AAyWorldCharacter* Char = Cast<AAyWorldCharacter>(GetPawn());
	if (PauseMenuWidget || !WorldMapWidgetClass || !IsLocalPlayerController() || (Char && Char->IsInDialogue()))
	{
		return;
	}
	WorldMapWidget = CreateWidget<UAyWorldMapWidget>(this, WorldMapWidgetClass);
	if (!WorldMapWidget)
	{
		return;
	}
	WorldMapWidget->OnCloseRequested.AddUObject(this, &AAyWorldPlayerController::CloseWorldMap);
	WorldMapWidget->AddToViewport(18);
	SetPause(true);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(WorldMapWidget->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	SetInputMode(Mode);
	bShowMouseCursor = true;
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::Hidden); }
	if (MapOpenSound) { UGameplayStatics::PlaySound2D(this, MapOpenSound, 0.8f); }
}

void AAyWorldPlayerController::ToggleCraftScreen()
{
	if (CraftScreen) { CloseCraftScreen(); } else { OpenCraftScreen(nullptr); }
}

void AAyWorldPlayerController::OpenCraftScreen(AAyWorkbench* Workbench)
{
	AAyWorldCharacter* Char = Cast<AAyWorldCharacter>(GetPawn());
	if (CraftScreen || PauseMenuWidget || WorldMapWidget || !IsLocalPlayerController() || !Char || Char->IsInDialogue() || !Char->GetInventoryComponent())
	{
		return;
	}
	CraftScreen = CreateWidget<UAyCraftScreen>(this, UAyCraftScreen::StaticClass());
	if (!CraftScreen)
	{
		return;
	}
	CraftScreen->Setup(Char->GetInventoryComponent(), Workbench);
	CraftScreen->OnCloseRequested.AddUObject(this, &AAyWorldPlayerController::CloseCraftScreen);
	CraftScreen->AddToViewport(16);
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	SetInputMode(Mode);
	bShowMouseCursor = true;
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::Hidden); }
	if (MapOpenSound) { UGameplayStatics::PlaySound2D(this, MapOpenSound, 0.5f, 1.3f); }
}

void AAyWorldPlayerController::OpenManual()
{
	const AAyWorldCharacter* Char = Cast<AAyWorldCharacter>(GetPawn());
	if (ManualScreen || CraftScreen || PauseMenuWidget || WorldMapWidget || !IsLocalPlayerController() || (Char && Char->IsInDialogue()))
	{
		return;
	}
	ManualScreen = CreateWidget<UAyManualScreen>(this, UAyManualScreen::StaticClass());
	if (!ManualScreen)
	{
		return;
	}
	ManualScreen->Setup();
	ManualScreen->OnCloseRequested.AddUObject(this, &AAyWorldPlayerController::CloseManual);
	ManualScreen->AddToViewport(17);
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	SetInputMode(Mode);
	bShowMouseCursor = true;
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::Hidden); }
	if (ManualScreen->PageSound) { UGameplayStatics::PlaySound2D(this, ManualScreen->PageSound, 0.8f, 0.85f); }
}

void AAyWorldPlayerController::CloseManual()
{
	if (!ManualScreen)
	{
		return;
	}
	ManualScreen->RemoveFromParent();
	ManualScreen = nullptr;
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::HitTestInvisible); }
}

void AAyWorldPlayerController::ToggleDisasterScreen()
{
	if (DisasterScreen)
	{
		CloseDisasterScreen();
		return;
	}
	AAyDisasterDirector* D = AAyDisasterDirector::Get(this);
	if (D && D->GetArmed() != EAyDisaster::None)
	{
		D->Arm(EAyDisaster::None);
		return;
	}
	OpenDisasterScreen();
}

void AAyWorldPlayerController::OpenDisasterScreen()
{
	const AAyWorldCharacter* Char = Cast<AAyWorldCharacter>(GetPawn());
	if (DisasterScreen || ManualScreen || CraftScreen || PauseMenuWidget || WorldMapWidget || !IsLocalPlayerController() || (Char && Char->IsInDialogue()))
	{
		return;
	}
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(this)) { D->SetLaserFiring(false); }
	DisasterScreen = CreateWidget<UAyDisasterScreen>(this, UAyDisasterScreen::StaticClass());
	if (!DisasterScreen)
	{
		return;
	}
	DisasterScreen->Setup();
	DisasterScreen->OnCloseRequested.AddUObject(this, &AAyWorldPlayerController::CloseDisasterScreen);
	DisasterScreen->AddToViewport(17);
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	SetInputMode(Mode);
	bShowMouseCursor = true;
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::Hidden); }
	UGameplayStatics::PlaySound2D(this, AyFX::Sound(TEXT("S_UI_Compass")), 0.8f);
}

void AAyWorldPlayerController::CloseDisasterScreen()
{
	if (!DisasterScreen)
	{
		return;
	}
	DisasterScreen->RemoveFromParent();
	DisasterScreen = nullptr;
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::HitTestInvisible); }
}

void AAyWorldPlayerController::LaserPressed()
{
	if (DisasterScreen || ManualScreen || CraftScreen || PauseMenuWidget || WorldMapWidget)
	{
		return;
	}
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(this)) { D->SetLaserFiring(true); }
}

void AAyWorldPlayerController::LaserReleased()
{
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(this)) { D->SetLaserFiring(false); }
}

void AAyWorldPlayerController::AyDisaster(int32 Kind)
{
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(this)) { D->Launch((EAyDisaster)FMath::Clamp(Kind, 0, 4)); }
}

void AAyWorldPlayerController::AyWeather(int32 Kind)
{
	if (AAyWeatherDirector* W = AAyWeatherDirector::Get(this)) { W->SetWeather((EAyWeather)FMath::Clamp(Kind, 0, 3)); }
}

void AAyWorldPlayerController::AyHour(float Hour)
{
	if (AAyWeatherDirector* W = AAyWeatherDirector::Get(this)) { W->SetHour(Hour); }
}

void AAyWorldPlayerController::AyLaser(int32 bFire)
{
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(this)) { D->SetLaserFiring(bFire != 0); }
}

void AAyWorldPlayerController::AyCalm()
{
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(this)) { D->CalmAll(); }
}

void AAyWorldPlayerController::AyFireTest()
{
	AAyDisasterDirector* D = AAyDisasterDirector::Get(this);
	if (!D || !GetPawn() || !PlayerCameraManager)
	{
		return;
	}
	const FVector At = GetPawn()->GetActorLocation() + PlayerCameraManager->GetCameraRotation().Vector().GetSafeNormal2D() * 1500.f;
	float Z = At.Z;
	D->GroundZ(FVector2D(At), Z);
	D->AddGroundFire(FVector(At.X, At.Y, Z), 500.f, 120.f);
}

void AAyWorldPlayerController::AyRepairTerrain()
{
	if (AAyDisasterDirector* D = AAyDisasterDirector::Get(this)) { D->RepairTerrain(); }
}

void AAyWorldPlayerController::ResetWorld()
{
	if (AAyWorldCharacter* Char = Cast<AAyWorldCharacter>(GetPawn()))
	{
		if (UAyCraftComponent* Craft = Char->GetCraftComponent())
		{
			Craft->AutosaveInterval = 0.f;
		}
	}
	UGameplayStatics::DeleteGameInSlot(UAyCraftSaveGame::SlotName, 0);
	UE_LOG(LogAyWorld, Log, TEXT("Monde réinitialisé : sauvegarde de l'artisanat effacée, carte relancée"));
	SetPause(false);
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)), true, TEXT("NoWelcome"));
}

void AAyWorldPlayerController::CloseCraftScreen()
{
	if (!CraftScreen)
	{
		return;
	}
	CraftScreen->RemoveFromParent();
	CraftScreen = nullptr;
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::HitTestInvisible); }
}

void AAyWorldPlayerController::CloseWorldMap()
{
	if (!WorldMapWidget)
	{
		return;
	}
	WorldMapWidget->RemoveFromParent();
	WorldMapWidget = nullptr;
	SetPause(false);
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
	if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::HitTestInvisible); }
	if (MapOpenSound) { UGameplayStatics::PlaySound2D(this, MapOpenSound, 0.5f, 1.15f); }
}

void AAyWorldPlayerController::SetHUDHidden(bool bHideHUD)
{
	if (HUDWidget)
	{
		HUDWidget->SetVisibility(bHideHUD ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	}
}

void AAyWorldPlayerController::AyRevealMap()
{
	if (UAyMapSubsystem* Sub = UAyMapSubsystem::Get(GetWorld()))
	{
		Sub->RevealAll();
	}
}

void AAyWorldPlayerController::AyMapClick(float U, float V)
{
	if (!WorldMapWidget)
	{
		return;
	}
	FSlateApplication& App = FSlateApplication::Get();
	const FVector2D At = WorldMapWidget->UVToAbsolute(FVector2D(U, V));
	App.SetCursorPos(At);
	{
		const FWidgetPath Path = App.LocateWindowUnderMouse(At, App.GetInteractiveTopLevelWindows());
		FString Chain;
		for (int32 i = FMath::Max(0, Path.Widgets.Num() - 6); i < Path.Widgets.Num(); ++i)
		{
			Chain += Path.Widgets[i].Widget->GetTypeAsString() + TEXT(" > ");
		}
		UE_LOG(LogAyWorld, Log, TEXT("AyMapClick : sous le curseur %s ; captation %d"), *Chain, App.HasAnyMouseCaptor() ? 1 : 0);
	}
	const FPointerEvent Move(0, At, At, TSet<FKey>(), EKeys::Invalid, 0.f, FModifierKeysState());
	App.ProcessMouseMoveEvent(Move);
	const FPointerEvent Down(0, At, At, TSet<FKey>({ EKeys::LeftMouseButton }), EKeys::LeftMouseButton, 0.f, FModifierKeysState());
	App.ProcessMouseButtonDownEvent(nullptr, Down);
	const FPointerEvent Up(0, At, At, TSet<FKey>(), EKeys::LeftMouseButton, 0.f, FModifierKeysState());
	App.ProcessMouseButtonUpEvent(Up);
	UE_LOG(LogAyWorld, Log, TEXT("AyMapClick %.3f %.3f -> écran %s"), U, V, *At.ToString());
}

bool AAyWorldPlayerController::ShouldUseTouchControls() const
{
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}
