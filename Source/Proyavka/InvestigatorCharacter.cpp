#include "InvestigatorCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"

AInvestigatorCharacter::AInvestigatorCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// Камера от первого лица
	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 64.0f));
	FirstPersonCamera->bUsePawnControlRotation = true;

	// Фонарь (белый свет по умолчанию)
	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(FirstPersonCamera);
	Flashlight->SetRelativeLocation(FVector(15.0f, 12.0f, -10.0f));
	Flashlight->SetIntensity(3000.0f);
	Flashlight->SetOuterConeAngle(38.0f);
	Flashlight->SetInnerConeAngle(20.0f);
	Flashlight->SetLightColor(FLinearColor(1.0f, 0.96f, 0.9f));

	// Базовая скорость шага и разрешение приседать
	GetCharacterMovement()->MaxWalkSpeed = 250.0f;
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
}

void AInvestigatorCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Подключаем IMC_Default к контроллеру игрока
	if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			if (DefaultMappingContext)
			{
				Subsystem->AddMappingContext(DefaultMappingContext, 0);
			}
		}
	}
}

void AInvestigatorCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInput = CastChecked<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (MoveAction)
			EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AInvestigatorCharacter::Move);

		if (LookAction)
			EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &AInvestigatorCharacter::Look);

		if (SprintAction)
		{
			EnhancedInput->BindAction(SprintAction, ETriggerEvent::Started, this, &AInvestigatorCharacter::StartSprint);
			EnhancedInput->BindAction(SprintAction, ETriggerEvent::Completed, this, &AInvestigatorCharacter::StopSprint);
		}

		if (CrouchAction)
		{
			EnhancedInput->BindAction(CrouchAction, ETriggerEvent::Started, this, &AInvestigatorCharacter::StartCrouch);
			EnhancedInput->BindAction(CrouchAction, ETriggerEvent::Completed, this, &AInvestigatorCharacter::StopCrouch);
		}

		if (ToggleLampAction)
			EnhancedInput->BindAction(ToggleLampAction, ETriggerEvent::Started, this, &AInvestigatorCharacter::ToggleLamp);

		if (SwitchLightAction)
			EnhancedInput->BindAction(SwitchLightAction, ETriggerEvent::Started, this, &AInvestigatorCharacter::SwitchLightMode);

		if (TakePhotoAction)
			EnhancedInput->BindAction(TakePhotoAction, ETriggerEvent::Started, this, &AInvestigatorCharacter::TakePhoto);
	}
}

void AInvestigatorCharacter::Move(const FInputActionValue& Value)
{
	FVector2D MovementVector = Value.Get<FVector2D>();
	if (Controller != nullptr)
	{
		AddMovementInput(GetActorForwardVector(), MovementVector.Y);
		AddMovementInput(GetActorRightVector(), MovementVector.X);
	}
}

void AInvestigatorCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookAxisVector = Value.Get<FVector2D>();
	if (Controller != nullptr)
	{
		AddControllerYawInput(LookAxisVector.X);
		AddControllerPitchInput(LookAxisVector.Y);
	}
}

void AInvestigatorCharacter::StartSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = 450.0f;
}

void AInvestigatorCharacter::StopSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = 250.0f;
}

void AInvestigatorCharacter::StartCrouch()
{
	Crouch();
}

void AInvestigatorCharacter::StopCrouch()
{
	UnCrouch();
}

void AInvestigatorCharacter::ToggleLamp()
{
	bIsLampOn = !bIsLampOn;
	Flashlight->SetVisibility(bIsLampOn);
}

void AInvestigatorCharacter::SwitchLightMode()
{
	bIsUVMode = !bIsUVMode;

	if (bIsUVMode)
	{
		// Ультрафиолет: узкий луч, слабый фиолетовый свет
		Flashlight->SetOuterConeAngle(20.0f);
		Flashlight->SetInnerConeAngle(10.0f);
		Flashlight->SetIntensity(800.0f);
		Flashlight->SetLightColor(FLinearColor(0.35f, 0.05f, 1.0f));
	}
	else
	{
		// Белый свет: широкий луч
		Flashlight->SetOuterConeAngle(38.0f);
		Flashlight->SetInnerConeAngle(20.0f);
		Flashlight->SetIntensity(3000.0f);
		Flashlight->SetLightColor(FLinearColor(1.0f, 0.96f, 0.9f));
	}
}

void AInvestigatorCharacter::TakePhoto()
{
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Cyan, TEXT("Click! Снимок сделан."));
	}
}