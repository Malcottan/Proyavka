#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LevelCompleteWidget.generated.h"

class UTextBlock;
class UButton;

/**
 * Экран завершения расследования.
 * WBP_LevelComplete наследуется от этого класса: Txt_Summary + Btn_Restart.
 */
UCLASS()
class PROYAVKA_API ULevelCompleteWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;

	UFUNCTION()
	void OnRestartClicked();

	UPROPERTY(meta = (BindWidget))
	UTextBlock* Txt_Summary = nullptr;

	UPROPERTY(meta = (BindWidget))
	UButton* Btn_Restart = nullptr;
};
