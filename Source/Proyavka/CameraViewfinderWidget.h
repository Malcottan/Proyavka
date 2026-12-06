#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CameraViewfinderWidget.generated.h"

class UTextBlock;
class AInvestigatorCharacter;

/**
 * Базовая C++-логика видоискателя.
 * WBP_CameraViewfinder наследуется от этого класса и содержит только текстовые блоки:
 * Txt_Zoom, Txt_UVFlash, Txt_Focus, Txt_Shots.
 * Все значения читаются из AInvestigatorCharacter в NativeTick.
 */
UCLASS()
class PROYAVKA_API UCameraViewfinderWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget))
	UTextBlock* Txt_Zoom = nullptr;

	UPROPERTY(meta = (BindWidget))
	UTextBlock* Txt_UVFlash = nullptr;

	UPROPERTY(meta = (BindWidget))
	UTextBlock* Txt_Focus = nullptr;

	UPROPERTY(meta = (BindWidget))
	UTextBlock* Txt_Shots = nullptr;

	AInvestigatorCharacter* GetInvestigator() const;
};
