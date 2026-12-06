#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "Templates/SubclassOf.h"
#include "InvestigatorCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class USpotLightComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UMaterialParameterCollection;
class UInputMappingContext;
class UInputAction;
class UUserWidget;
class UInteractionPromptWidget;
class UMainHUDWidget;
class ULevelCompleteWidget;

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

	// Уникальный идентификатор улики (имя актора), чтобы не засчитывать её дважды.
	UPROPERTY(BlueprintReadOnly, Category = "Photo")
	FName ClueID = NAME_None;

	UPROPERTY(BlueprintReadWrite, Category = "Photo")
	bool bIsDeveloped = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnClueProgressUpdated, int32, Found, int32, Total);

UCLASS()
class PROYAVKA_API AInvestigatorCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AInvestigatorCharacter();
	virtual void Tick(float DeltaTime) override;

	// ---------------- Состояние экипировки и камеры ----------------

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

	// Рабочая яркость импульса УФ-вспышки (прежние 10000-35000 были слишком яркими).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Viewfinder")
	float UVFlashIntensity = 1800.0f;

	// Узкая «туннельная» подсветка автофокуса: тусклая, чтобы не слепить в темноте.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Viewfinder")
	float UVFocusAssistIntensity = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Viewfinder")
	float UVFocusAssistOuterCone = 14.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Viewfinder")
	float UVFocusAssistRadius = 500.0f;

	// Широкий угол самой вспышки при съёмке.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Viewfinder")
	float UVFlashOuterCone = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Viewfinder")
	float UVFlashRadius = 1400.0f;

	// Высота глаз: на этот уровень поднимается камера в видоискателе.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Viewfinder")
	float ViewfinderEyeHeightOffset = 68.0f;

	// ---------------- UI и материалы ----------------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UI")
	bool bIsInventoryOpen = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UUserWidget> InventoryWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UUserWidget> ViewfinderWidgetClass;

	// Виджет подсказки взаимодействия [E].
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI")
	TSubclassOf<UUserWidget> InteractionPromptWidgetClass;

	// Основной HUD с прогрессом улик.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI")
	TSubclassOf<UUserWidget> MainHUDWidgetClass;

	// Экран завершения расследования.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI")
	TSubclassOf<UUserWidget> LevelCompleteWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flashlight|MPC")
	UMaterialParameterCollection* MPC_Flashlight = nullptr;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "UI")
	UUserWidget* InventoryWidget = nullptr;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "UI")
	UUserWidget* ViewfinderWidget = nullptr;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "UI")
	UInteractionPromptWidget* InteractionPromptWidget = nullptr;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "UI")
	UMainHUDWidget* MainHUDWidget = nullptr;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "UI")
	ULevelCompleteWidget* LevelCompleteWidget = nullptr;

	// ---------------- Прогресс улик ----------------

	// Сколько всего уникальных улик на уровне (настраивается в BP_Investigator).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clues")
	int32 TotalCluesOnLevel = 3;

	// Уникальные улики, зафиксированные на проявленных фото.
	UPROPERTY(BlueprintReadOnly, Category = "Clues")
	TSet<FName> DiscoveredClueIDs;

	UPROPERTY(BlueprintAssignable, Category = "Clues")
	FOnClueProgressUpdated OnClueProgressUpdated;

	UFUNCTION(BlueprintPure, Category = "Clues")
	int32 GetDiscoveredCluesCount() const { return DiscoveredClueIDs.Num(); }

	UFUNCTION(BlueprintPure, Category = "Clues")
	int32 GetTotalCluesOnLevel() const { return TotalCluesOnLevel; }

	// Все улики найдены: можно открыть дверь / завершить уровень в BP.
	UFUNCTION(BlueprintImplementableEvent, Category = "Clues")
	void OnAllCluesFound();

	// ---------------- Публичный API ----------------

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	void EquipItem(EHandItem NewItem);

	UFUNCTION(BlueprintCallable, Category = "UI")
	void ToggleInventory();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void OpenInventory();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void CloseInventory();

	// Финал расследования: показать экран завершения уровня.
	UFUNCTION(BlueprintCallable, Category = "Investigation")
	void CompleteInvestigation();

	// Пополнение плёнки при подборе кассет на уровне
	UFUNCTION(BlueprintCallable, Category = "Camera|Film")
	void AddFilmShots(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Camera|Film")
	void MarkPhotoDeveloped(int32 PhotoIndex);

	UFUNCTION(BlueprintPure, Category = "Camera|Film")
	int32 GetCurrentFilmShots() const { return CurrentFilmShots; }

	UFUNCTION(BlueprintPure, Category = "Camera|Film")
	int32 GetMaxFilmShots() const { return MaxFilmShots; }

	UFUNCTION(BlueprintPure, Category = "Camera|Film")
	bool IsFilmInfinite() const { return bInfiniteFilm; }

	// Фокус: текущая дистанция и дистанция до цели под прицелом (см).
	UFUNCTION(BlueprintPure, Category = "Camera|Viewfinder")
	float GetCurrentFocusDistance() const { return FocusDistance; }

	UFUNCTION(BlueprintPure, Category = "Camera|Viewfinder")
	float GetTargetFocusDistance() const;

	// Опциональные визуальные хуки. Вся логика уже в C++; в BP их можно оставить пустыми.
	UFUNCTION(BlueprintImplementableEvent, Category = "Equipment")
	void OnEquippedItemChanged(EHandItem NewItem);

	UFUNCTION(BlueprintImplementableEvent, Category = "Camera|Viewfinder")
	void OnViewfinderStateChanged(bool bActive);

	UFUNCTION(BlueprintImplementableEvent, Category = "Camera|Viewfinder")
	void OnUVFlashPulse(bool bActive, FVector FlashLocation, FVector FlashDirection);

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	// ---------------- Компоненты ----------------

	// Штатив и камера от третьего лица
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	USpringArmComponent* CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	UCameraComponent* FollowCamera;

	// Объектив фотоаппарата для захвата кадров
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	USceneCaptureComponent2D* PhotoCamera;

	// УФ-вспышка видоискателя (создаётся строго после FollowCamera)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera|Viewfinder")
	USpotLightComponent* UVFlashLight;

	// Ручной фонарь
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Equipment")
	USpotLightComponent* Flashlight;

	// ---------------- Настройки плёнки и отснятые кадры ----------------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Film")
	bool bInfiniteFilm = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Film")
	int32 MaxFilmShots = 12;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera|Film")
	int32 CurrentFilmShots = 12;

	UPROPERTY(BlueprintReadOnly, Category = "Camera|Film")
	TArray<FPhotoRecord> CapturedPhotos;

	// ---------------- Ассеты управления ----------------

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
	UInputAction* CameraZoomAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* CameraFocusAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* ToggleUVFlashAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* ToggleLampAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* SwitchLightAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* TakePhotoAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* InteractAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	UInputAction* ToggleInventoryAction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	float InteractRange = 480.0f;

	// ---------------- Обработчики действий ----------------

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
	void Interact();

	void EnterViewfinder();
	void ExitViewfinder();
	void HandleCameraZoom(const FInputActionValue& Value);
	void HandleCameraFocus(const FInputActionValue& Value);
	void ToggleUVFlash();

	// Завершение плавного входа/выхода из видоискателя (таймеры).
	void CompleteEnterViewfinder();
	void CompleteExitViewfinder();

	// Серия пред-импульсов УФ-вспышки перед основным затвором.
	void AdvancePhotoPulse();

	// Кадр: синхронизация объектива, CaptureScene, проверка улик и списание плёнки.
	void CaptureFrame();

	// Дистанция от камеры до поверхности по центру кадра (до 1500 см).
	float ComputeSurfaceDistance() const;

private:
	bool bIsLampOn = true;
	bool bIsUVMode = false;
	bool bIsAiming = false;
	bool bIsSprinting = false;
	bool bUVFlashPulseActive = false;

	// Идёт серия импульсов/съёмка: повторный ЛКМ игнорируется.
	bool bIsTakingPhoto = false;
	int32 UVFlashPulseStep = 0;

	// Плавный наезд камеры при входе/выходе из видоискателя.
	bool bIsEnteringViewfinder = false;
	bool bIsExitingViewfinder = false;
	FTimerHandle EnterViewfinderTimerHandle;
	FTimerHandle ExitViewfinderTimerHandle;
	float DefaultCameraArmLength = 220.0f;
	FVector DefaultCameraSocketOffset = FVector(0.0f, 45.0f, 65.0f);

	float TargetViewfinderFOV = 75.0f;
	FTimerHandle PhotoSequenceTimerHandle;

	void UpdateMovementSpeed();

	// Подсказка [E] для интерактивных объектов перед камерой.
	void UpdateInteractionPrompt();

	// Пишет в MPC_Flashlight те же параметры, что и обычный УФ-фонарь:
	// LightLocation, LightDirection, IsUVActive, ConeCosAngle.
	void WriteFlashlightMPC(const FVector& InLocation, const FVector& InDirection, float InUVActive, float InOuterConeAngle);
};
