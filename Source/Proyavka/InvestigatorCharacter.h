#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "InvestigatorCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class USpotLightComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UMaterialParameterCollection;
class UInputMappingContext;
class UInputAction;

UENUM(BlueprintType)
enum class EHandItem : uint8
{
	None		UMETA(DisplayName = "Пустые руки"),
	Flashlight	UMETA(DisplayName = "УФ-фонарь"),
	Camera		UMETA(DisplayName = "Фотоаппарат")
};

USTRUCT(BlueprintType)
struct FPhotoRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Photo")
	UTextureRenderTarget2D* Image = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Photo")
	bool bContainsClue = false;

	UPROPERTY(BlueprintReadOnly, Category = "Photo")
	FName ClueTag = NAME_None;

	UPROPERTY(BlueprintReadWrite, Category = "Photo")
	bool bIsDeveloped = false;
};

UCLASS()
class PROYAVKA_API AInvestigatorCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AInvestigatorCharacter();
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Equipment")
	EHandItem EquippedItem = EHandItem::Flashlight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera|Viewfinder")
	bool bIsInViewfinder = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera|Viewfinder")
	bool bIsInFocus = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera|Viewfinder")
	float CurrentZoomMultiplier = 1.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera|Viewfinder")
	float FocusDistance = 200.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera|Viewfinder")
	float TargetSurfaceDistance = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Viewfinder")
	bool bUVFlashEnabled = true;

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	void EquipItem(EHandItem NewItem);

	UFUNCTION(BlueprintImplementableEvent, Category = "Equipment")
	void OnEquippedItemChanged(EHandItem NewItem);

	UFUNCTION(BlueprintImplementableEvent, Category = "Camera|Viewfinder")
	void OnViewfinderStateChanged(bool bActive);

	UFUNCTION(BlueprintImplementableEvent, Category = "Camera|Viewfinder")
	void OnUVFlashPulse(bool bActive, FVector FlashLocation, FVector FlashDirection);

	// Пополнение плёнки при подборе кассет на уровне
	UFUNCTION(BlueprintCallable, Category = "Camera|Film")
	void AddFilmShots(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Camera|Film")
	void MarkPhotoDeveloped(int32 PhotoIndex);

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera|Viewfinder")
	class USpotLightComponent* UVFlashLight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* CameraZoomAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* CameraFocusAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* ToggleUVFlashAction;

	float TargetViewfinderFOV = 75.0f;
	FTimerHandle UVFlashTimerHandle;

	void EnterViewfinder();
	void ExitViewfinder();
	void HandleCameraZoom(const struct FInputActionValue& Value);
	void HandleCameraFocus(const struct FInputActionValue& Value);
	void ToggleUVFlash();
	void EndUVFlashPulse();

	// Штатив и камера от третьего лица
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	USpringArmComponent* CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	UCameraComponent* FollowCamera;

	// Объектив фотоаппарата для захвата кадров
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	USceneCaptureComponent2D* PhotoCamera;

	// Ручной фонарь
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Equipment")
	USpotLightComponent* Flashlight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Equipment")
	UMaterialParameterCollection* FlashlightMPC;

	// Настройки плёнки и отснятые кадры
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Film")
	bool bInfiniteFilm = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Film")
	int32 MaxFilmShots = 12;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera|Film")
	int32 CurrentFilmShots = 12;

	UPROPERTY(BlueprintReadOnly, Category = "Camera|Film")
	TArray<FPhotoRecord> CapturedPhotos;

	// Ассеты управления
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputMappingContext* DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* LookAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* SprintAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* CrouchAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* AimAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* ToggleLampAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* SwitchLightAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* TakePhotoAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* InteractAction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	float InteractRange = 480.0f;

	void Interact();

	// Обработчики действий
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartSprint();
	void StopSprint();
	void StartCrouch();
	void StopCrouch();
	void StartAim();
	void StopAim();
	void ToggleLamp();
	void SwitchLightMode();
	void TakePhoto();

private:
	bool bIsLampOn = true;
	bool bIsUVMode = false;
	bool bIsAiming = false;
	bool bIsSprinting = false;

	void UpdateMovementSpeed();
};