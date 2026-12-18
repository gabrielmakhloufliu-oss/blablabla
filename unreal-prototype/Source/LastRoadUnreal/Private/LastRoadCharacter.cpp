#include "LastRoadCharacter.h"

#include "LastRoadWeaponComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/ConstructorHelpers.h"

ALastRoadCharacter::ALastRoadCharacter()
{
    PrimaryActorTick.bCanEverTick = false;
    bUseControllerRotationYaw = false;

    SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
    SpringArm->SetupAttachment(RootComponent);
    SpringArm->TargetArmLength = 400.0f;
    SpringArm->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
    SpringArm->bUsePawnControlRotation = true;

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);

    WeaponComponent = CreateDefaultSubobject<ULastRoadWeaponComponent>(TEXT("WeaponComponent"));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (CubeAsset.Succeeded())
    {
        UStaticMeshComponent* BodyVisual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyVisual"));
        BodyVisual->SetupAttachment(GetCapsuleComponent());
        BodyVisual->SetStaticMesh(CubeAsset.Object);
        BodyVisual->SetRelativeScale3D(FVector(0.5f, 0.5f, 1.0f));
        BodyVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);

        UStaticMeshComponent* WeaponVisual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponVisual"));
        WeaponVisual->SetupAttachment(GetCapsuleComponent());
        WeaponVisual->SetStaticMesh(CubeAsset.Object);
        WeaponVisual->SetRelativeLocation(FVector(35.0f, 25.0f, 40.0f));
        WeaponVisual->SetRelativeScale3D(FVector(0.15f, 0.6f, 0.15f));
        WeaponVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
}

void ALastRoadCharacter::BeginPlay()
{
    Super::BeginPlay();

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(1, 8.0f, FColor::Cyan, TEXT("Prototype La Derniere Route - detruisez les 4 nids"));
    }
}

void ALastRoadCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    check(PlayerInputComponent);

    PlayerInputComponent->BindAxis("MoveForward", this, &ALastRoadCharacter::MoveForward);
    PlayerInputComponent->BindAxis("MoveRight", this, &ALastRoadCharacter::MoveRight);
    PlayerInputComponent->BindAxis("Turn", this, &ALastRoadCharacter::Turn);
    PlayerInputComponent->BindAxis("LookUp", this, &ALastRoadCharacter::LookUp);

    PlayerInputComponent->BindAction("Jump", IE_Pressed, this, &ACharacter::Jump);
    PlayerInputComponent->BindAction("Jump", IE_Released, this, &ACharacter::StopJumping);
    PlayerInputComponent->BindAction("Fire", IE_Pressed, this, &ALastRoadCharacter::Fire);
    PlayerInputComponent->BindAction("Reload", IE_Pressed, this, &ALastRoadCharacter::Reload);
    PlayerInputComponent->BindAction("UpgradeWeapon", IE_Pressed, this, &ALastRoadCharacter::UpgradeWeapon);
    PlayerInputComponent->BindAction("SelectWeapon1", IE_Pressed, this, &ALastRoadCharacter::SelectWeapon1);
    PlayerInputComponent->BindAction("SelectWeapon2", IE_Pressed, this, &ALastRoadCharacter::SelectWeapon2);
    PlayerInputComponent->BindAction("SelectWeapon3", IE_Pressed, this, &ALastRoadCharacter::SelectWeapon3);
}

void ALastRoadCharacter::MoveForward(float Value)
{
    AddMovementInput(GetActorForwardVector(), Value);
}

void ALastRoadCharacter::MoveRight(float Value)
{
    AddMovementInput(GetActorRightVector(), Value);
}

void ALastRoadCharacter::Turn(float Value)
{
    AddControllerYawInput(Value);
}

void ALastRoadCharacter::LookUp(float Value)
{
    AddControllerPitchInput(Value);
}

void ALastRoadCharacter::Fire()
{
    if (WeaponComponent)
    {
        WeaponComponent->Fire();
    }
}

void ALastRoadCharacter::Reload()
{
    if (WeaponComponent)
    {
        WeaponComponent->Reload();
    }
}

void ALastRoadCharacter::UpgradeWeapon()
{
    if (WeaponComponent)
    {
        WeaponComponent->UpgradeCurrentWeapon();
    }
}

void ALastRoadCharacter::SelectWeapon1()
{
    if (WeaponComponent)
    {
        WeaponComponent->SelectWeapon(0);
    }
}

void ALastRoadCharacter::SelectWeapon2()
{
    if (WeaponComponent)
    {
        WeaponComponent->SelectWeapon(1);
    }
}

void ALastRoadCharacter::SelectWeapon3()
{
    if (WeaponComponent)
    {
        WeaponComponent->SelectWeapon(2);
    }
}

void ALastRoadCharacter::AddUpgradePoints(int32 Amount)
{
    UpgradePoints += Amount;

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(3, 4.0f, FColor::Green, FString::Printf(TEXT("+%d point(s) d'amelioration"), Amount));
    }
}

bool ALastRoadCharacter::SpendUpgradePoint()
{
    if (UpgradePoints <= 0)
    {
        return false;
    }

    --UpgradePoints;
    return true;
}
