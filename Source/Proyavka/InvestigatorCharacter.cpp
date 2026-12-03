#include "InvestigatorCharacter.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"

AInvestigatorCharacter::AInvestigatorCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	GetCharacterMovement()->MaxWalkSpeed = 250.0f;
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;

	// Штатив камеры за спиной со смещением вправо через плечо
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetCapsuleComponent());
	CameraBoom->TargetArmLength = 220.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 45.0f, 65.0f);
	CameraBoom->bUsePawnControlRotation = true;

	// Камера крепится к концу штатива
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Фонарь крепится спереди на уровне груди/правой руки
	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(GetCapsuleComponent());
	Flashlight->SetRelativeLocation(FVector(30.0f, 18.0f, 20.0f));
	Flashlight->SetIntensity(3000.0f);
	Flashlight->SetOuterConeAngle(38.0f);
	Flashlight->SetInnerConeAngle(20.0f);
	Flashlight->SetLightColor(FLinearColor(1.0f, 0.96f, 0.9f));
}

void AInvestigatorCharacter::BeginPlay()
{
	Super::BeginPlay();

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

void AInvestigatorCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 1. Поворот фонаря за камерой по вертикали и горизонтали
	if (Flashlight && Controller)
	{
		FRotator ControlRot = Controller->GetControlRotation();
		FRotator DeltaRot = (ControlRot - GetActorRotation()).GetNormalized();

		float ClampedPitch = FMath::Clamp(DeltaRot.Pitch, -65.0f, 65.0f);
		// При прицеливании корпус уже повёрнут за камерой, без прицела даём вращать фонарь на +-85 градусов
		float ClampedYaw = bIsAiming ? -2.5f : FMath::Clamp(DeltaRot.Yaw, -85.0f, 85.0f);

		FRotator TargetLightRot(ClampedPitch, ClampedYaw, 0.0f);
		Flashlight->SetRelativeRotation(FMath::RInterpTo(Flashlight->GetRelativeRotation(), TargetLightRot, DeltaTime, 18.0f));
	}

	// 2. Плавное приближение камеры через плечо при зажатии ПКМ
	if (CameraBoom && FollowCamera)
	{
		float TargetArm = bIsAiming ? 115.0f : 220.0f;
		FVector TargetOffset = bIsAiming ? FVector(0.0f, 52.0f, 68.0f) : FVector(0.0f, 45.0f, 65.0f);
		float TargetFOV = bIsAiming ? 72.0f : 90.0f;

		CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, TargetArm, DeltaTime, 10.0f);
		CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, TargetOffset, DeltaTime, 10.0f);
		FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetFOV, DeltaTime, 10.0f));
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

		if (AimAction)
		{
			EnhancedInput->BindAction(AimAction, ETriggerEvent::Started, this, &AInvestigatorCharacter::StartAim);
			EnhancedInput->BindAction(AimAction, ETriggerEvent::Completed, this, &AInvestigatorCharacter::StopAim);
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
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0.0f, Rotation.Yaw, 0.0f);

		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		AddMovementInput(ForwardDirection, MovementVector.Y);
		AddMovementInput(RightDirection, MovementVector.X);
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

void AInvestigatorCharacter::UpdateMovementSpeed()
{
	if (bIsAiming)
	{
		GetCharacterMovement()->MaxWalkSpeed = 160.0f;
	}
	else if (bIsSprinting)
	{
		GetCharacterMovement()->MaxWalkSpeed = 450.0f;
	}
	else
	{
		GetCharacterMovement()->MaxWalkSpeed = 250.0f;
	}
}

void AInvestigatorCharacter::StartSprint()
{
	bIsSprinting = true;
	UpdateMovementSpeed();
}

void AInvestigatorCharacter::StopSprint()
{
	bIsSprinting = false;
	UpdateMovementSpeed();
}

void AInvestigatorCharacter::StartCrouch()
{
	Crouch();
}

void AInvestigatorCharacter::StopCrouch()
{
	UnCrouch();
}

void AInvestigatorCharacter::StartAim()
{
	bIsAiming = true;
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	UpdateMovementSpeed();
}

void AInvestigatorCharacter::StopAim()
{
	bIsAiming = false;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	UpdateMovementSpeed();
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
		Flashlight->SetOuterConeAngle(20.0f);
		Flashlight->SetInnerConeAngle(10.0f);
		Flashlight->SetIntensity(800.0f);
		Flashlight->SetLightColor(FLinearColor(0.35f, 0.05f, 1.0f));
	}
	else
	{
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