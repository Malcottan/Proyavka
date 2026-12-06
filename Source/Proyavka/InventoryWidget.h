#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InventoryWidget.generated.h"

class UButton;
class AInvestigatorCharacter;

/**
 * Базовая C++-логика инвентаря.
 * WBP_Inventory наследуется от этого класса и содержит только визуальные элементы:
 * Btn_Flashlight, Btn_Camera, Btn_Hands.
 */
UCLASS()
class PROYAVKA_API UInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(meta = (BindWidget))
	UButton* Btn_Flashlight = nullptr;

	UPROPERTY(meta = (BindWidget))
	UButton* Btn_Camera = nullptr;

	UPROPERTY(meta = (BindWidget))
	UButton* Btn_Hands = nullptr;

	UFUNCTION()
	void OnFlashlightClicked();

	UFUNCTION()
	void OnCameraClicked();

	UFUNCTION()
	void OnHandsClicked();

	AInvestigatorCharacter* GetInvestigator() const;
};
