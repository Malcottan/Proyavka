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
};

UCLASS()
class PROYAVKA_API AInvestigatorCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AInvestigatorCharacter();
	virtual void Tick(float DeltaTime) override;

	// Пополнение плёнки при подборе кассет на уровне
	UFUNCTION(BlueprintCallable, Category = "Camera|Film")
	void AddFilmShots(int32 Amount);

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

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