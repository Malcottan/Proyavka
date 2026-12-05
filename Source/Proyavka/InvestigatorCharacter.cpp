#include "InvestigatorCharacter.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InteractableInterface.h"
#include "TimerManager.h"

AInvestigatorCharacter::AInvestigatorCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// компонент фиолетовой вспышки
	UVFlashLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("UVFlashLight"));
	UVFlashLight->SetupAttachment(FollowCamera);
	UVFlashLight->SetIntensity(0.0f);
	UVFlashLight->SetLightColor(FLinearColor(0.55f, 0.05f, 1.0f));
	UVFlashLight->SetOuterConeAngle(42.0f);
	UVFlashLight->SetInnerConeAngle(24.0f);
	UVFlashLight->SetAttenuationRadius(1400.0f);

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

	// Основная камера игрока
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Камера для снимков (рендерит кадр только по команде CaptureScene)
	PhotoCamera = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("PhotoCamera"));
	PhotoCamera->SetupAttachment(FollowCamera);
	PhotoCamera->bCaptureEveryFrame = false;
	PhotoCamera->bCaptureOnMovement = false;
	PhotoCamera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	PhotoCamera->FOVAngle = 70.0f;

	// Ручной фонарь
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

	if (UVFlashLight && FollowCamera)
	{
		UVFlashLight->AttachToComponent(FollowCamera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}

	CurrentFilmShots = MaxFilmShots;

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

	// 1. Поворот фонаря за камерой
	if (Flashlight && Controller)
	{
		FRotator ControlRot = Controller->GetControlRotation();
		FRotator DeltaRot = (ControlRot - GetActorRotation()).GetNormalized();

		float ClampedPitch = FMath::Clamp(DeltaRot.Pitch, -65.0f, 65.0f);
		float ClampedYaw = bIsAiming ? -2.5f : FMath::Clamp(DeltaRot.Yaw, -85.0f, 85.0f);

		FRotator TargetLightRot(ClampedPitch, ClampedYaw, 0.0f);
		Flashlight->SetRelativeRotation(FMath::RInterpTo(Flashlight->GetRelativeRotation(), TargetLightRot, DeltaTime, 18.0f));
	}

	// 2. Передача координат и режима фонаря в шейдеры УФ-улик
	if (Flashlight && FlashlightMPC)
	{
		const FVector LightLoc = Flashlight->GetComponentLocation();
		const FVector LightDir = Flashlight->GetForwardVector();
		const float HalfConeRad = FMath::DegreesToRadians(Flashlight->OuterConeAngle);
		const float CosAngle = FMath::Cos(HalfConeRad);

		UKismetMaterialLibrary::SetVectorParameterValue(this, FlashlightMPC, FName("LightLocation"), FLinearColor(LightLoc.X, LightLoc.Y, LightLoc.Z, 1.0f));
		UKismetMaterialLibrary::SetVectorParameterValue(this, FlashlightMPC, FName("LightDirection"), FLinearColor(LightDir.X, LightDir.Y, LightDir.Z, 0.0f));
		UKismetMaterialLibrary::SetScalarParameterValue(this, FlashlightMPC, FName("IsUVActive"), (bIsLampOn && bIsUVMode) ? 1.0f : 0.0f);
		UKismetMaterialLibrary::SetScalarParameterValue(this, FlashlightMPC, FName("ConeCosAngle"), CosAngle);
	}

	// 3. Плавный зум камеры при удержании ПКМ
	if (CameraBoom && FollowCamera)
	{
		float TargetArm = bIsAiming ? 115.0f : 220.0f;
		FVector TargetOffset = bIsAiming ? FVector(0.0f, 52.0f, 68.0f) : FVector(0.0f, 45.0f, 65.0f);
		float TargetFOV = bIsAiming ? 72.0f : 90.0f;

		CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, TargetArm, DeltaTime, 10.0f);
		CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, TargetOffset, DeltaTime, 10.0f);
		FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetFOV, DeltaTime, 10.0f));
	}

	// расчёт дистанции фокуса и плавный зум, когда включён видоискатель
	if (bIsInViewfinder && FollowCamera)
	{
		FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetViewfinderFOV, DeltaTime, 12.0f));
		CurrentZoomMultiplier = 75.0f / FMath::Max(FollowCamera->FieldOfView, 25.0f);

		const FVector Start = FollowCamera->GetComponentLocation();
		const FVector End = Start + (FollowCamera->GetForwardVector() * 1500.0f);

		FHitResult Hit;
		FCollisionQueryParams Params;
		Params.AddIgnoredActor(this);

		if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
		{
			TargetSurfaceDistance = Hit.Distance;
		}
		else
		{
			TargetSurfaceDistance = 1500.0f;
		}

		bIsInFocus = FMath::Abs(FocusDistance - TargetSurfaceDistance) <= 65.0f;

		FollowCamera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;
		FollowCamera->PostProcessSettings.DepthOfFieldFocalDistance = FocusDistance;
		FollowCamera->PostProcessSettings.bOverride_DepthOfFieldFstop = true;
		FollowCamera->PostProcessSettings.DepthOfFieldFstop = 1.4f;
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

		if (CameraZoomAction)
			EnhancedInput->BindAction(CameraZoomAction, ETriggerEvent::Triggered, this, &AInvestigatorCharacter::HandleCameraZoom);

		if (CameraFocusAction)
			EnhancedInput->BindAction(CameraFocusAction, ETriggerEvent::Triggered, this, &AInvestigatorCharacter::HandleCameraFocus);

		if (ToggleUVFlashAction)
			EnhancedInput->BindAction(ToggleUVFlashAction, ETriggerEvent::Started, this, &AInvestigatorCharacter::ToggleUVFlash);

		if (ToggleLampAction)
			EnhancedInput->BindAction(ToggleLampAction, ETriggerEvent::Started, this, &AInvestigatorCharacter::ToggleLamp);

		if (SwitchLightAction)
			EnhancedInput->BindAction(SwitchLightAction, ETriggerEvent::Started, this, &AInvestigatorCharacter::SwitchLightMode);

		if (TakePhotoAction)
			EnhancedInput->BindAction(TakePhotoAction, ETriggerEvent::Started, this, &AInvestigatorCharacter::TakePhoto);
	
		if (InteractAction)
			EnhancedInput->BindAction(InteractAction, ETriggerEvent::Started, this, &AInvestigatorCharacter::Interact);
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
	if (EquippedItem == EHandItem::Camera)
	{
		EnterViewfinder();
		return;
	}
	if (EquippedItem == EHandItem::Flashlight)
	{
		bIsAiming = true;
		bUseControllerRotationYaw = true;
		GetCharacterMovement()->bOrientRotationToMovement = false;
		UpdateMovementSpeed();
	}
}

void AInvestigatorCharacter::StopAim()
{
	if (bIsInViewfinder)
	{
		ExitViewfinder();
		return;
	}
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

void AInvestigatorCharacter::AddFilmShots(int32 Amount)
{
	CurrentFilmShots = FMath::Clamp(CurrentFilmShots + Amount, 0, MaxFilmShots);
}

void AInvestigatorCharacter::TakePhoto()
{
	if (EquippedItem != EHandItem::Camera || !bIsInViewfinder) return;
	if (!bInfiniteFilm && CurrentFilmShots <= 0)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, TEXT("Плёнка закончилась! (0 кадров)"));
		}
		return;
	}

	if (!bInfiniteFilm)
	{
		CurrentFilmShots = FMath::Max(0, CurrentFilmShots - 1);
	}

	if (PhotoCamera && FollowCamera)
	{
		PhotoCamera->FOVAngle = FollowCamera->FieldOfView;
		PhotoCamera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;
		PhotoCamera->PostProcessSettings.DepthOfFieldFocalDistance = FocusDistance;
		PhotoCamera->PostProcessSettings.bOverride_DepthOfFieldFstop = true;
		PhotoCamera->PostProcessSettings.DepthOfFieldFstop = 1.4f;
	}

	if (bUVFlashEnabled && UVFlashLight && FollowCamera)
	{
		UVFlashLight->SetIntensity(35000.0f);
		OnUVFlashPulse(true, FollowCamera->GetComponentLocation(), FollowCamera->GetForwardVector());

		GetWorldTimerManager().ClearTimer(UVFlashTimerHandle);
		GetWorldTimerManager().SetTimer(UVFlashTimerHandle, this, &AInvestigatorCharacter::EndUVFlashPulse, 0.14f, false);
	}

	// Создаём текстуру 4:3 под снимок и захватываем кадр
	UTextureRenderTarget2D* NewPhotoRT = UKismetRenderingLibrary::CreateRenderTarget2D(this, 426, 320, RTF_RGBA8);
	if (PhotoCamera && NewPhotoRT)
	{
		PhotoCamera->TextureTarget = NewPhotoRT;
		PhotoCamera->CaptureScene();
	}

	// Проверяем попадание улики в центр кадра на дистанции до 6.5 метров
	bool bFoundClue = false;
	FName FoundTag = NAME_None;

	if (FollowCamera)
	{
		const FVector Start = FollowCamera->GetComponentLocation();
		const FVector End = Start + (FollowCamera->GetForwardVector() * 650.0f);

		TArray<FHitResult> HitResults;
		TArray<AActor*> ActorsToIgnore;
		ActorsToIgnore.Add(this);

		UKismetSystemLibrary::SphereTraceMulti(
			this,
			Start,
			End,
			45.0f,
			UEngineTypes::ConvertToTraceType(ECC_Visibility),
			false,
			ActorsToIgnore,
			EDrawDebugTrace::None,
			HitResults,
			true
		);

		for (const FHitResult& Hit : HitResults)
		{
			AActor* HitActor = Hit.GetActor();
			if (!HitActor || !bIsInFocus) continue;

			if (HitActor->ActorHasTag(FName("UVClue")))
			{
				const bool bHasUVLight = (bIsLampOn && bIsUVMode) || bUVFlashEnabled;
				if (bHasUVLight)
				{
					bFoundClue = true;
					FoundTag = FName("UVClue");
					break;
				}
			}
			else if (HitActor->ActorHasTag(FName("Clue")))
			{
				bFoundClue = true;
				FoundTag = FName("Clue");
				break;
			}
		}
	}

	FPhotoRecord NewRecord;
	NewRecord.Image = NewPhotoRT;
	NewRecord.bContainsClue = bFoundClue;
	NewRecord.ClueTag = FoundTag;
	CapturedPhotos.Add(NewRecord);

	if (GEngine)
	{
		FString FilmText = bInfiniteFilm
			? TEXT("∞")
			: FString::Printf(TEXT("%d/%d"), CurrentFilmShots, MaxFilmShots);

		if (bFoundClue)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green,
				FString::Printf(TEXT("Щёлк! Улика (%s) заснята! Кадров: %s"), *FoundTag.ToString(), *FilmText));
		}
		else
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.5f, FColor::Cyan,
				FString::Printf(TEXT("Щёлк! Снимок сохранён. Кадров: %s"), *FilmText));
		}
	}
}

void AInvestigatorCharacter::MarkPhotoDeveloped(int32 PhotoIndex)
{
	if (CapturedPhotos.IsValidIndex(PhotoIndex))
	{
		CapturedPhotos[PhotoIndex].bIsDeveloped = true;
	}
}

void AInvestigatorCharacter::Interact()
{
	if (bIsInViewfinder) return;
	if (!FollowCamera) return;

	const FVector Start = FollowCamera->GetComponentLocation();
	const FVector End = Start + (FollowCamera->GetForwardVector() * InteractRange);

	FHitResult HitResult;
	TArray<AActor*> ActorsToIgnore;
	ActorsToIgnore.Add(this);

	bool bHit = UKismetSystemLibrary::SphereTraceSingle(
		this,
		Start,
		End,
		22.0f,
		UEngineTypes::ConvertToTraceType(ECC_Visibility),
		false,
		ActorsToIgnore,
		EDrawDebugTrace::None,
		HitResult,
		true
	);

	if (bHit && HitResult.GetActor())
	{
		AActor* HitActor = HitResult.GetActor();
		if (HitActor->GetClass()->ImplementsInterface(UInteractableInterface::StaticClass()))
		{
			IInteractableInterface::Execute_OnInteract(HitActor, this);
		}
	}
}
void AInvestigatorCharacter::EquipItem(EHandItem NewItem)
{
	if (bIsInViewfinder)
	{
		ExitViewfinder();
	}

	EquippedItem = NewItem;
	OnEquippedItemChanged(NewItem);
}

void AInvestigatorCharacter::EnterViewfinder()
{
	if (bIsInViewfinder) return;
	bIsInViewfinder = true;
	TargetViewfinderFOV = 75.0f;

	if (GetMesh())
	{
		GetMesh()->SetOwnerNoSee(true);
	}

	OnViewfinderStateChanged(true);
}

void AInvestigatorCharacter::ExitViewfinder()
{
	if (!bIsInViewfinder) return;
	bIsInViewfinder = false;

	if (GetMesh())
	{
		GetMesh()->SetOwnerNoSee(false);
	}

	if (FollowCamera)
	{
		FollowCamera->SetFieldOfView(90.0f);
		FollowCamera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = false;
		FollowCamera->PostProcessSettings.bOverride_DepthOfFieldFstop = false;
	}

	OnViewfinderStateChanged(false);
}

void AInvestigatorCharacter::HandleCameraZoom(const FInputActionValue& Value)
{
	if (!bIsInViewfinder) return;
	const float Axis = Value.Get<float>();
	TargetViewfinderFOV = FMath::Clamp(TargetViewfinderFOV - (Axis * 6.0f), 25.0f, 75.0f);
}

void AInvestigatorCharacter::HandleCameraFocus(const FInputActionValue& Value)
{
	if (!bIsInViewfinder) return;
	const float Axis = Value.Get<float>();
	FocusDistance = FMath::Clamp(FocusDistance + (Axis * 220.0f * GetWorld()->GetDeltaSeconds()), 50.0f, 1500.0f);
}

void AInvestigatorCharacter::ToggleUVFlash()
{
	if (!bIsInViewfinder) return;
	bUVFlashEnabled = !bUVFlashEnabled;
}

void AInvestigatorCharacter::EndUVFlashPulse()
{
	if (UVFlashLight)
	{
		UVFlashLight->SetIntensity(0.0f);
	}
	OnUVFlashPulse(false, FVector::ZeroVector, FVector::ForwardVector);
}