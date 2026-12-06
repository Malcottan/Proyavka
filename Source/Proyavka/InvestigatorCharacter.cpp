#include "InvestigatorCharacter.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SpotLightComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ExitDoor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InteractionPromptWidget.h"
#include "InteractableInterface.h"
#include "Kismet/GameplayStatics.h"
#include "LevelCompleteWidget.h"
#include "MainHUDWidget.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "TimerManager.h"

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

	// Основная камера игрока
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// ВАЖНО: УФ-вспышка создаётся и крепится только ПОСЛЕ FollowCamera,
	// иначе SetupAttachment получает невалидный указатель и компонент отваливается.
	UVFlashLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("UVFlashLight"));
	UVFlashLight->SetupAttachment(FollowCamera);
	UVFlashLight->SetIntensity(0.0f);
	UVFlashLight->SetLightColor(FLinearColor(0.55f, 0.05f, 1.0f));
	UVFlashLight->SetOuterConeAngle(42.0f);
	UVFlashLight->SetInnerConeAngle(24.0f);
	UVFlashLight->SetAttenuationRadius(1400.0f);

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

	// Страховка на случай, если компонент пересоздался при загрузке BP.
	if (UVFlashLight && FollowCamera)
	{
		UVFlashLight->AttachToComponent(FollowCamera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}

	// Перебиваем закэшированную в BP_Investigator яркость: на старте уровня вспышка выключена.
	if (UVFlashLight)
	{
		UVFlashLight->SetIntensity(0.0f);
	}
	bUVFlashPulseActive = false;
	bIsTakingPhoto = false;
	UVFlashPulseStep = 0;

	// Запоминаем исходное положение штатива, чтобы вернуть его после видоискателя.
	if (CameraBoom)
	{
		DefaultCameraArmLength = CameraBoom->TargetArmLength;
		DefaultCameraSocketOffset = CameraBoom->SocketOffset;
	}

	CurrentFilmShots = MaxFilmShots;

	// Подсказка взаимодействия [E] создаётся один раз и живёт скрытой.
	if (InteractionPromptWidgetClass)
	{
		InteractionPromptWidget = CreateWidget<UInteractionPromptWidget>(GetWorld(), InteractionPromptWidgetClass);
		if (InteractionPromptWidget)
		{
			InteractionPromptWidget->AddToViewport(5);
			InteractionPromptWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	// Основной HUD с прогрессом улик.
	if (MainHUDWidgetClass)
	{
		MainHUDWidget = CreateWidget<UMainHUDWidget>(GetWorld(), MainHUDWidgetClass);
		if (MainHUDWidget)
		{
			MainHUDWidget->AddToViewport(0);
			MainHUDWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
	}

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

	// 2. УФ-свет: фонарь в руках или слабая подсветка автофокуса в видоискателе.
	//    Пока идёт импульс вспышки, параметры пишет сам импульс — не перетираем их.
	if (!bUVFlashPulseActive)
	{
		const bool bFocusAssist = bIsInViewfinder && bUVFlashEnabled && !bIsTakingPhoto;

		if (UVFlashLight)
		{
			if (bFocusAssist)
			{
				// Узкий тусклый луч-туннель по центру видоискателя.
				UVFlashLight->SetIntensity(UVFocusAssistIntensity);
				UVFlashLight->SetInnerConeAngle(6.0f);
				UVFlashLight->SetOuterConeAngle(UVFocusAssistOuterCone);
				UVFlashLight->SetAttenuationRadius(UVFocusAssistRadius);
			}
			else
			{
				UVFlashLight->SetIntensity(0.0f);
			}
		}

		if (MPC_Flashlight)
		{
			if (bFocusAssist && UVFlashLight)
			{
				// Слабый УФ, чтобы навести резкость на скрытую улику до нажатия ЛКМ.
				WriteFlashlightMPC(
					UVFlashLight->GetComponentLocation(),
					UVFlashLight->GetForwardVector(),
					1.0f,
					UVFocusAssistOuterCone);
			}
			else if (Flashlight)
			{
				const bool bLampUV = bIsLampOn && bIsUVMode && EquippedItem == EHandItem::Flashlight;
				WriteFlashlightMPC(
					Flashlight->GetComponentLocation(),
					Flashlight->GetForwardVector(),
					bLampUV ? 1.0f : 0.0f,
					Flashlight->OuterConeAngle);
			}
		}
	}

	// 3. Плавный наезд камеры при входе в видоискатель.
	if (bIsEnteringViewfinder && CameraBoom)
	{
		CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, 35.0f, DeltaTime, 12.0f);
		// Поднимаем камеру на уровень глаз, а не на уровень пояса.
		CameraBoom->SocketOffset = FMath::VInterpTo(
			CameraBoom->SocketOffset,
			FVector(0.0f, 0.0f, ViewfinderEyeHeightOffset),
			DeltaTime,
			12.0f);

		if (FollowCamera)
		{
			FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetViewfinderFOV, DeltaTime, 12.0f));
		}
	}

	// 4. Плавный зум камеры при удержании ПКМ (не мешаем видоискателю и переходам)
	if (!bIsInViewfinder && !bIsEnteringViewfinder && !bIsExitingViewfinder && CameraBoom && FollowCamera)
	{
		float TargetArm = bIsAiming ? 115.0f : 220.0f;
		FVector TargetOffset = bIsAiming ? FVector(0.0f, 52.0f, 68.0f) : FVector(0.0f, 45.0f, 65.0f);
		float TargetFOV = bIsAiming ? 72.0f : 90.0f;

		CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, TargetArm, DeltaTime, 10.0f);
		CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, TargetOffset, DeltaTime, 10.0f);
		FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetFOV, DeltaTime, 10.0f));
	}

	// 5. Расчёт дистанции фокуса и плавный зум, когда включён видоискатель
	if (bIsInViewfinder && FollowCamera)
	{
		FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetViewfinderFOV, DeltaTime, 12.0f));
		CurrentZoomMultiplier = 75.0f / FMath::Max(FollowCamera->FieldOfView, 25.0f);

		TargetSurfaceDistance = ComputeSurfaceDistance();

		// Комфортный допуск резкости: проще поймать улику в фокус.
		bIsInFocus = FMath::Abs(FocusDistance - TargetSurfaceDistance) <= 140.0f;

		FollowCamera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;
		FollowCamera->PostProcessSettings.DepthOfFieldFocalDistance = FocusDistance;
		FollowCamera->PostProcessSettings.bOverride_DepthOfFieldFstop = true;
		FollowCamera->PostProcessSettings.DepthOfFieldFstop = 1.4f;
	}

	// 6. Подсказка [E] для интерактивных объектов перед камерой.
	UpdateInteractionPrompt();
}

float AInvestigatorCharacter::ComputeSurfaceDistance() const
{
	if (!FollowCamera || !GetWorld())
	{
		return 1500.0f;
	}

	const FVector Start = FollowCamera->GetComponentLocation();
	const FVector End = Start + (FollowCamera->GetForwardVector() * 1500.0f);

	TArray<FHitResult> Hits;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);

	GetWorld()->LineTraceMultiByChannel(Hits, Start, End, ECC_Visibility, Params);

	// УФ-улика видна только под УФ-светом; иначе луч фокуса проходит сквозь неё.
	const bool bUVLightActive = bUVFlashEnabled || (bIsLampOn && bIsUVMode);
	const FName UVClueTag(TEXT("UVClue"));

	// Хиты приходят отсортированными по дистанции: берём первое видимое препятствие.
	for (const FHitResult& Hit : Hits)
	{
		AActor* HitActor = Hit.GetActor();
		if (!HitActor)
		{
			continue;
		}

		if (HitActor->IsHidden())
		{
			continue;
		}

		const UPrimitiveComponent* HitComponent = Hit.GetComponent();
		if (!HitComponent || !HitComponent->IsVisible())
		{
			continue;
		}

		if (HitActor->ActorHasTag(UVClueTag) && !bUVLightActive)
		{
			continue;
		}

		return Hit.Distance;
	}

	return 1500.0f;
}

float AInvestigatorCharacter::GetTargetFocusDistance() const
{
	return ComputeSurfaceDistance();
}

void AInvestigatorCharacter::WriteFlashlightMPC(const FVector& InLocation, const FVector& InDirection, float InUVActive, float InOuterConeAngle)
{
	if (!MPC_Flashlight)
	{
		return;
	}

	// Ровно те же имена и значения, что использует обычный УФ-фонарь в Tick().
	UKismetMaterialLibrary::SetVectorParameterValue(this, MPC_Flashlight, FName("LightLocation"),
		FLinearColor(InLocation.X, InLocation.Y, InLocation.Z, 1.0f));
	UKismetMaterialLibrary::SetVectorParameterValue(this, MPC_Flashlight, FName("LightDirection"),
		FLinearColor(InDirection.X, InDirection.Y, InDirection.Z, 0.0f));
	UKismetMaterialLibrary::SetScalarParameterValue(this, MPC_Flashlight, FName("IsUVActive"), InUVActive);
	UKismetMaterialLibrary::SetScalarParameterValue(this, MPC_Flashlight, FName("ConeCosAngle"),
		FMath::Cos(FMath::DegreesToRadians(InOuterConeAngle)));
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

		// IA_Inventory обрабатывается полностью в C++.
		if (ToggleInventoryAction)
			EnhancedInput->BindAction(ToggleInventoryAction, ETriggerEvent::Started, this, &AInvestigatorCharacter::ToggleInventory);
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
	if (bIsInventoryOpen)
	{
		return;
	}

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
	// Пока идёт вход в видоискатель, bIsInViewfinder ещё false — отменяем и его.
	if (bIsInViewfinder || bIsEnteringViewfinder)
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
	if (bIsInventoryOpen)
	{
		return;
	}
	if (EquippedItem != EHandItem::Flashlight)
	{
		return;
	}

	bIsLampOn = !bIsLampOn;
	Flashlight->SetVisibility(bIsLampOn);
}

void AInvestigatorCharacter::SwitchLightMode()
{
	if (bIsInventoryOpen)
	{
		return;
	}
	if (EquippedItem != EHandItem::Flashlight)
	{
		return;
	}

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
	if (bInfiniteFilm)
	{
		CurrentFilmShots = FMath::Max(0, CurrentFilmShots + Amount);
		return;
	}

	CurrentFilmShots = FMath::Clamp(CurrentFilmShots + Amount, 0, MaxFilmShots);
}

void AInvestigatorCharacter::TakePhoto()
{
	if (bIsInventoryOpen)
	{
		return;
	}

	// Серия импульсов уже идёт — повторный ЛКМ игнорируем.
	if (bIsTakingPhoto)
	{
		return;
	}

	if (EquippedItem != EHandItem::Camera || !bIsInViewfinder || !PhotoCamera || !FollowCamera)
	{
		return;
	}

	if (!bInfiniteFilm && CurrentFilmShots <= 0)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, TEXT("Плёнка закончилась! (0 кадров)"));
		}
		return;
	}

	// Без УФ-вспышки кадр делается сразу.
	if (!bUVFlashEnabled || !UVFlashLight)
	{
		CaptureFrame();
		return;
	}

	// С УФ-вспышкой — серия пред-импульсов, затем основной затвор.
	bIsTakingPhoto = true;
	UVFlashPulseStep = 0;
	bUVFlashPulseActive = true;
	AdvancePhotoPulse();
}

void AInvestigatorCharacter::AdvancePhotoPulse()
{
	if (!UVFlashLight)
	{
		bIsTakingPhoto = false;
		bUVFlashPulseActive = false;
		UVFlashPulseStep = 0;
		CaptureFrame();
		return;
	}

	const float PulseDuration = 0.06f;
	const float PulsePause = 0.09f;
	const float ShutterHold = 0.12f;

	switch (UVFlashPulseStep)
	{
	case 0:
		// Шаг 0: короткий пред-импульс. Конус раскрываем на широкий угол вспышки.
		UVFlashPulseStep = 1;
		UVFlashLight->SetInnerConeAngle(22.0f);
		UVFlashLight->SetOuterConeAngle(UVFlashOuterCone);
		UVFlashLight->SetAttenuationRadius(UVFlashRadius);
		UVFlashLight->SetIntensity(UVFlashIntensity * 0.5f);
		GetWorldTimerManager().SetTimer(PhotoSequenceTimerHandle, this, &AInvestigatorCharacter::AdvancePhotoPulse, PulseDuration, false);
		break;

	case 1:
		// Пауза после первого пред-импульса.
		UVFlashPulseStep = 2;
		UVFlashLight->SetIntensity(0.0f);
		GetWorldTimerManager().SetTimer(PhotoSequenceTimerHandle, this, &AInvestigatorCharacter::AdvancePhotoPulse, PulsePause, false);
		break;

	case 2:
		// Шаг 1: второй пред-импульс.
		UVFlashPulseStep = 3;
		UVFlashLight->SetIntensity(UVFlashIntensity * 0.65f);
		GetWorldTimerManager().SetTimer(PhotoSequenceTimerHandle, this, &AInvestigatorCharacter::AdvancePhotoPulse, PulseDuration, false);
		break;

	case 3:
		// Пауза перед основным затвором.
		UVFlashPulseStep = 4;
		UVFlashLight->SetIntensity(0.0f);
		GetWorldTimerManager().SetTimer(PhotoSequenceTimerHandle, this, &AInvestigatorCharacter::AdvancePhotoPulse, PulsePause, false);
		break;

	case 4:
		// Шаг 2: полная вспышка, проявление УФ-улик и сам кадр.
		UVFlashPulseStep = 5;
		UVFlashLight->SetInnerConeAngle(22.0f);
		UVFlashLight->SetOuterConeAngle(UVFlashOuterCone);
		UVFlashLight->SetAttenuationRadius(UVFlashRadius);
		UVFlashLight->SetIntensity(UVFlashIntensity);
		WriteFlashlightMPC(
			UVFlashLight->GetComponentLocation(),
			UVFlashLight->GetForwardVector(),
			1.0f,
			UVFlashOuterCone);
		OnUVFlashPulse(true, UVFlashLight->GetComponentLocation(), UVFlashLight->GetForwardVector());

		CaptureFrame();

		GetWorldTimerManager().SetTimer(PhotoSequenceTimerHandle, this, &AInvestigatorCharacter::AdvancePhotoPulse, ShutterHold, false);
		break;

	case 5:
	default:
		// Гасим вспышку и разблокируем съёмку.
		UVFlashPulseStep = 0;
		UVFlashLight->SetIntensity(0.0f);
		WriteFlashlightMPC(
			UVFlashLight->GetComponentLocation(),
			UVFlashLight->GetForwardVector(),
			0.0f,
			UVFlashOuterCone);
		OnUVFlashPulse(false, UVFlashLight->GetComponentLocation(), UVFlashLight->GetForwardVector());
		bUVFlashPulseActive = false;
		bIsTakingPhoto = false;
		break;
	}
}

void AInvestigatorCharacter::CaptureFrame()
{
	if (!PhotoCamera || !FollowCamera)
	{
		bIsTakingPhoto = false;
		return;
	}

	if (!bInfiniteFilm)
	{
		CurrentFilmShots = FMath::Max(0, CurrentFilmShots - 1);
	}

	// Синхронизируем объектив с видоискателем: тот же FOV и та же ГРИП.
	PhotoCamera->FOVAngle = FollowCamera->FieldOfView;
	PhotoCamera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance =
		FollowCamera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance;
	PhotoCamera->PostProcessSettings.DepthOfFieldFocalDistance =
		FollowCamera->PostProcessSettings.DepthOfFieldFocalDistance;
	PhotoCamera->PostProcessSettings.bOverride_DepthOfFieldFstop =
		FollowCamera->PostProcessSettings.bOverride_DepthOfFieldFstop;
	PhotoCamera->PostProcessSettings.DepthOfFieldFstop =
		FollowCamera->PostProcessSettings.DepthOfFieldFstop;

	// Создаём текстуру 4:3 под снимок и захватываем кадр
	UTextureRenderTarget2D* NewPhotoRT = UKismetRenderingLibrary::CreateRenderTarget2D(this, 426, 320, RTF_RGBA8);
	if (NewPhotoRT)
	{
		PhotoCamera->TextureTarget = NewPhotoRT;
		PhotoCamera->CaptureScene();
	}

	// Улика засчитывается только в фокусе и в пределах 6.5 метров.
	bool bFoundClue = false;
	FName FoundTag = NAME_None;
	AActor* FoundClueActor = nullptr;

	const FName ClueTag(TEXT("Clue"));
	const FName UVClueTag(TEXT("UVClue"));

	if (bIsInFocus)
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
			if (!HitActor)
			{
				continue;
			}

			if (HitActor->ActorHasTag(UVClueTag))
			{
				// УФ-улика видна только под УФ-фонарём или на импульсе УФ-вспышки.
				const bool bHasUVLight = (bIsLampOn && bIsUVMode) || bUVFlashEnabled;
				if (bHasUVLight)
				{
					bFoundClue = true;
					FoundTag = UVClueTag;
					FoundClueActor = HitActor;
					break;
				}
			}
			else if (HitActor->ActorHasTag(ClueTag))
			{
				bFoundClue = true;
				FoundTag = ClueTag;
				FoundClueActor = HitActor;
				break;
			}
		}
	}

	FPhotoRecord NewRecord;
	NewRecord.Image = NewPhotoRT;
	NewRecord.bContainsClue = bFoundClue;
	NewRecord.ClueTag = FoundTag;
	// ID улики — имя актора: так одна и та же улика не засчитается дважды.
	NewRecord.ClueID = FoundClueActor ? FoundClueActor->GetFName() : NAME_None;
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
	if (!CapturedPhotos.IsValidIndex(PhotoIndex))
	{
		return;
	}

	CapturedPhotos[PhotoIndex].bIsDeveloped = true;

	const FPhotoRecord& Photo = CapturedPhotos[PhotoIndex];
	if (!Photo.bContainsClue)
	{
		return;
	}

	// Уникальный ID: имя актора улики (fallback — тег).
	FName ClueID = Photo.ClueID;
	if (ClueID.IsNone())
	{
		ClueID = Photo.ClueTag;
	}
	if (ClueID.IsNone() || DiscoveredClueIDs.Contains(ClueID))
	{
		return;
	}

	DiscoveredClueIDs.Add(ClueID);
	OnClueProgressUpdated.Broadcast(DiscoveredClueIDs.Num(), TotalCluesOnLevel);

	if (DiscoveredClueIDs.Num() >= TotalCluesOnLevel)
	{
		// Все улики собраны: открываем выходные двери уровня.
		TArray<AActor*> ExitDoorActors;
		UGameplayStatics::GetAllActorsOfClass(this, AExitDoor::StaticClass(), ExitDoorActors);
		for (AActor* DoorActor : ExitDoorActors)
		{
			if (AExitDoor* ExitDoor = Cast<AExitDoor>(DoorActor))
			{
				ExitDoor->UnlockDoor();
			}
		}

		// HUD показывает, что выход открыт.
		if (MainHUDWidget)
		{
			MainHUDWidget->SetAllCluesFoundMessage();
		}

		OnAllCluesFound();
	}
}

void AInvestigatorCharacter::CompleteInvestigation()
{
	if (LevelCompleteWidget)
	{
		return;
	}

	if (!LevelCompleteWidgetClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("AInvestigatorCharacter: LevelCompleteWidgetClass не задан в Class Defaults (BP_Investigator)"));
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC)
	{
		return;
	}

	LevelCompleteWidget = CreateWidget<ULevelCompleteWidget>(PC, LevelCompleteWidgetClass);
	if (!LevelCompleteWidget)
	{
		return;
	}

	LevelCompleteWidget->AddToViewport(50);

	if (MainHUDWidget)
	{
		MainHUDWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (InteractionPromptWidget)
	{
		InteractionPromptWidget->SetVisibility(ESlateVisibility::Collapsed);
	}

	PC->SetShowMouseCursor(true);
	PC->SetIgnoreLookInput(true);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(LevelCompleteWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(InputMode);
}

void AInvestigatorCharacter::Interact()
{
	if (bIsInventoryOpen)
	{
		return;
	}
	if (bIsInViewfinder)
	{
		return;
	}
	if (!FollowCamera)
	{
		return;
	}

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

void AInvestigatorCharacter::UpdateInteractionPrompt()
{
	if (!InteractionPromptWidget)
	{
		return;
	}

	const bool bCanPrompt = !bIsInventoryOpen && !bIsInViewfinder && !bIsEnteringViewfinder && !bIsExitingViewfinder;

	AActor* Interactable = nullptr;

	if (bCanPrompt && FollowCamera && GetWorld())
	{
		// Луч от уровня глаз персонажа, а не от камеры за спиной: иначе вся
		// дистанция уходит на TargetArmLength и подсказка не появляется вблизи.
		const FVector EyeLocation = GetActorLocation() + FVector(0.0f, 0.0f, ViewfinderEyeHeightOffset);
		const FVector Start = EyeLocation;
		const FVector End = Start + (FollowCamera->GetForwardVector() * 220.0f);

		FHitResult HitResult;
		TArray<AActor*> ActorsToIgnore;
		ActorsToIgnore.Add(this);

		const bool bHit = UKismetSystemLibrary::SphereTraceSingle(
			this,
			Start,
			End,
			20.0f,
			UEngineTypes::ConvertToTraceType(ECC_Visibility),
			false,
			ActorsToIgnore,
			EDrawDebugTrace::None,
			HitResult,
			true);

		if (bHit && HitResult.GetActor())
		{
			AActor* HitActor = HitResult.GetActor();
			if (HitActor->GetClass()->ImplementsInterface(UInteractableInterface::StaticClass()))
			{
				Interactable = HitActor;
			}
		}
	}

	if (!Interactable)
	{
		InteractionPromptWidget->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	FText PromptText = IInteractableInterface::Execute_GetInteractPrompt(Interactable);
	if (PromptText.IsEmpty())
	{
		PromptText = FText::FromString(TEXT("[E] Взаимодействовать"));
	}

	InteractionPromptWidget->SetPromptText(PromptText);
	InteractionPromptWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void AInvestigatorCharacter::EquipItem(EHandItem NewItem)
{
	if (bIsInViewfinder || bIsEnteringViewfinder)
	{
		ExitViewfinder();
	}

	EquippedItem = NewItem;

	if (NewItem != EHandItem::Flashlight)
	{
		// Любой другой предмет в руках — фонарь полностью выключен.
		bIsLampOn = false;
		if (Flashlight)
		{
			Flashlight->SetVisibility(false);
			Flashlight->SetIntensity(0.0f);
		}
		if (MPC_Flashlight && !bUVFlashPulseActive)
		{
			WriteFlashlightMPC(
				Flashlight ? Flashlight->GetComponentLocation() : FVector::ZeroVector,
				Flashlight ? Flashlight->GetForwardVector() : FVector::ForwardVector,
				0.0f,
				Flashlight ? Flashlight->OuterConeAngle : 38.0f);
		}
	}
	else
	{
		// Вернули фонарь в руки — снова включаем его штатную яркость.
		bIsLampOn = true;
		if (Flashlight)
		{
			Flashlight->SetVisibility(true);
			Flashlight->SetIntensity(bIsUVMode ? 800.0f : 3000.0f);
		}
	}

	OnEquippedItemChanged(NewItem);
}

void AInvestigatorCharacter::OpenInventory()
{
	if (bIsInventoryOpen)
	{
		return;
	}

	// Инвентарь открывается поверх мира: принудительно выходим из
	// прицеливания/видоискателя, даже если ПКМ всё ещё зажата.
	if (bIsInViewfinder || bIsEnteringViewfinder || bIsAiming)
	{
		StopAim();
	}

	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC)
	{
		return;
	}

	if (!InventoryWidgetClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("AInvestigatorCharacter: InventoryWidgetClass не задан в Class Defaults (BP_Investigator)"));
		return;
	}

	if (!InventoryWidget)
	{
		InventoryWidget = CreateWidget<UUserWidget>(PC, InventoryWidgetClass);
	}
	if (!InventoryWidget)
	{
		return;
	}

	if (!InventoryWidget->IsInViewport())
	{
		InventoryWidget->AddToViewport(20);
	}
	InventoryWidget->SetVisibility(ESlateVisibility::Visible);
	bIsInventoryOpen = true;

	PC->SetShowMouseCursor(true);
	PC->SetIgnoreLookInput(true);

	FInputModeGameAndUI InputMode;
	InputMode.SetWidgetToFocus(InventoryWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	PC->SetInputMode(InputMode);
}

void AInvestigatorCharacter::CloseInventory()
{
	if (!bIsInventoryOpen)
	{
		return;
	}
	bIsInventoryOpen = false;

	if (InventoryWidget)
	{
		InventoryWidget->RemoveFromParent();
		InventoryWidget = nullptr;
	}

	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetIgnoreLookInput(false);
		PC->SetShowMouseCursor(false);
	}
}

void AInvestigatorCharacter::ToggleInventory()
{
	if (bIsInventoryOpen)
	{
		CloseInventory();
	}
	else
	{
		OpenInventory();
	}
}

void AInvestigatorCharacter::EnterViewfinder()
{
	if (bIsInViewfinder || bIsEnteringViewfinder || bIsExitingViewfinder)
	{
		return;
	}

	bIsEnteringViewfinder = true;
	TargetViewfinderFOV = 75.0f;

	// Стартовый фокус выставляем сразу на цель перед камерой.
	TargetSurfaceDistance = ComputeSurfaceDistance();
	FocusDistance = TargetSurfaceDistance;

	// Плавно уходим в чёрный, пока камера наезжает на персонажа.
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, 0.22f, FLinearColor::Black, false, true);
		}
	}

	GetWorldTimerManager().ClearTimer(EnterViewfinderTimerHandle);
	GetWorldTimerManager().SetTimer(EnterViewfinderTimerHandle, this, &AInvestigatorCharacter::CompleteEnterViewfinder, 0.22f, false);
}

void AInvestigatorCharacter::CompleteEnterViewfinder()
{
	if (!bIsEnteringViewfinder)
	{
		return;
	}
	bIsEnteringViewfinder = false;
	bIsInViewfinder = true;

	if (CameraBoom)
	{
		CameraBoom->TargetArmLength = 0.0f;
		// Камера строго на уровне глаз персонажа.
		CameraBoom->SocketOffset = FVector(0.0f, 0.0f, ViewfinderEyeHeightOffset);
	}

	// Прячем от владельца все меши: тело и экипировку (SM_Camera, SM_Flashlight и т.д.),
	// чтобы 3D-модель фотоаппарата не перекрывала обзор в видоискателе.
	TArray<UMeshComponent*> OwnerMeshes;
	GetComponents<UMeshComponent>(OwnerMeshes);
	for (UMeshComponent* OwnerMesh : OwnerMeshes)
	{
		if (OwnerMesh)
		{
			OwnerMesh->SetOwnerNoSee(true);
		}
	}

	// Видоискатель — тоже C++: создаём/показываем виджет без BP-логики.
	if (ViewfinderWidgetClass && !ViewfinderWidget)
	{
		ViewfinderWidget = CreateWidget<UUserWidget>(GetWorld(), ViewfinderWidgetClass);
	}
	if (ViewfinderWidget)
	{
		if (!ViewfinderWidget->IsInViewport())
		{
			ViewfinderWidget->AddToViewport(10);
		}
		ViewfinderWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}

	// HUD не должен мешать в видоискателе.
	if (MainHUDWidget)
	{
		MainHUDWidget->SetVisibility(ESlateVisibility::Collapsed);
	}

	// Растемняем экран уже внутри видоискателя.
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, 0.20f, FLinearColor::Black, false, false);
		}
	}

	OnViewfinderStateChanged(true);
}

void AInvestigatorCharacter::ExitViewfinder()
{
	if (!bIsInViewfinder && !bIsEnteringViewfinder)
	{
		return;
	}

	// Критично: отменяем незавершённый вход, иначе быстрый клик ПКМ
	// оставил бы экран чёрным и камеру внутри головы.
	GetWorldTimerManager().ClearTimer(EnterViewfinderTimerHandle);
	bIsEnteringViewfinder = false;
	bIsExitingViewfinder = true;
	bIsInFocus = false;

	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, 0.14f, FLinearColor::Black, false, true);
		}
	}

	GetWorldTimerManager().ClearTimer(ExitViewfinderTimerHandle);
	GetWorldTimerManager().SetTimer(ExitViewfinderTimerHandle, this, &AInvestigatorCharacter::CompleteExitViewfinder, 0.14f, false);
}

void AInvestigatorCharacter::CompleteExitViewfinder()
{
	bIsExitingViewfinder = false;
	bIsInViewfinder = false;

	if (ViewfinderWidget)
	{
		ViewfinderWidget->SetVisibility(ESlateVisibility::Collapsed);
	}

	// Возвращаем видимость тела и всей экипировки от третьего лица.
	TArray<UMeshComponent*> OwnerMeshes;
	GetComponents<UMeshComponent>(OwnerMeshes);
	for (UMeshComponent* OwnerMesh : OwnerMeshes)
	{
		if (OwnerMesh)
		{
			OwnerMesh->SetOwnerNoSee(false);
		}
	}

	// Возвращаем камеру в исходное положение и сбрасываем УФ-подсветку фокуса.
	if (CameraBoom)
	{
		CameraBoom->TargetArmLength = DefaultCameraArmLength;
		CameraBoom->SocketOffset = DefaultCameraSocketOffset;
	}
	if (FollowCamera)
	{
		FollowCamera->SetFieldOfView(90.0f);
		FollowCamera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = false;
		FollowCamera->PostProcessSettings.bOverride_DepthOfFieldFstop = false;
	}
	if (UVFlashLight && !bUVFlashPulseActive)
	{
		UVFlashLight->SetIntensity(0.0f);
	}

	// Возвращаем HUD после выхода из видоискателя.
	if (MainHUDWidget)
	{
		MainHUDWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}

	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, 0.18f, FLinearColor::Black, false, false);
		}
	}

	OnViewfinderStateChanged(false);
}

void AInvestigatorCharacter::HandleCameraZoom(const FInputActionValue& Value)
{
	if (!bIsInViewfinder)
	{
		return;
	}
	const float Axis = Value.Get<float>();
	TargetViewfinderFOV = FMath::Clamp(TargetViewfinderFOV - (Axis * 6.0f), 25.0f, 75.0f);
}

void AInvestigatorCharacter::HandleCameraFocus(const FInputActionValue& Value)
{
	if (!bIsInViewfinder)
	{
		return;
	}
	// Направление строго по IMC_Default: E даёт +1 (фокус дальше),
	// Q идёт с InputModifierNegate (-1) и приближает фокус.
	const float Axis = Value.Get<float>();
	FocusDistance = FMath::Clamp(FocusDistance + (Axis * 220.0f * GetWorld()->GetDeltaSeconds()), 50.0f, 1500.0f);
}

void AInvestigatorCharacter::ToggleUVFlash()
{
	if (!bIsInViewfinder)
	{
		return;
	}
	bUVFlashEnabled = !bUVFlashEnabled;

	// Выключили вспышку — сразу гасим и слабую УФ-подсветку автофокуса.
	if (!bUVFlashEnabled && UVFlashLight && !bUVFlashPulseActive)
	{
		UVFlashLight->SetIntensity(0.0f);
	}
}
