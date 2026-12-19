#include "UI/AyTitleGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpectatorPawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AAyTitleCamera::AAyTitleCamera()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void AAyTitleCamera::BeginPlay()
{
	Super::BeginPlay();
	Elapsed = 0.f;
	if (UCameraComponent* Cam = GetCameraComponent())
	{
		Cam->SetFieldOfView(FieldOfView);
		Cam->bConstrainAspectRatio = false;
	}
	SetActorLocationAndRotation(StartLocation, StartRotation);
}

void AAyTitleCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;
	const float D = FMath::Max(Duration, 1.f);
	const float Phase = FMath::Fmod(Elapsed, 2.f * D) / D;
	const float T = Phase <= 1.f ? Phase : 2.f - Phase;
	const float Alpha = FMath::SmoothStep(0.f, 1.f, T);
	const FVector Loc = FMath::Lerp(StartLocation, EndLocation, Alpha);
	const FRotator Rot = FMath::Lerp(StartRotation, EndRotation, Alpha);
	SetActorLocationAndRotation(Loc, Rot);
}

AAyTitleGameMode::AAyTitleGameMode()
{
	DefaultPawnClass = nullptr;
	bStartPlayersAsSpectators = true;
	SpectatorClass = ASpectatorPawn::StaticClass();
	TitleCameraClass = AAyTitleCamera::StaticClass();
}

void AAyTitleGameMode::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();
	APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0);
	if (!World || !PC) { return; }

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	TitleCamera = World->SpawnActor<AAyTitleCamera>(TitleCameraClass ? TitleCameraClass.Get() : AAyTitleCamera::StaticClass(), Params);
	if (TitleCamera)
	{
		PC->SetViewTarget(TitleCamera);
	}
	PC->bShowMouseCursor = true;
	if (TitleWidgetClass)
	{
		TitleWidget = CreateWidget<UUserWidget>(PC, TitleWidgetClass);
		if (TitleWidget) { TitleWidget->AddToViewport(10); }
	}
	if (APawn* Spectator = PC->GetPawn())
	{
		Spectator->DisableInput(PC);
	}
	GetWorldTimerManager().SetTimer(ViewTargetTimer, this, &AAyTitleGameMode::EnsureViewTarget, 0.25f, true);
}

void AAyTitleGameMode::EnsureViewTarget()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	if (PC && TitleCamera && PC->GetViewTarget() != TitleCamera)
	{
		PC->SetViewTarget(TitleCamera);
		if (APawn* Spectator = PC->GetPawn()) { Spectator->DisableInput(PC); }
	}
}
