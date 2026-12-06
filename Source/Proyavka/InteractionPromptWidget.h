#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InteractionPromptWidget.generated.h"

class UTextBlock;

/**
 * Экранная подсказка взаимодействия [E].
 * WBP_InteractionPrompt наследуется от этого класса и содержит только Txt_Prompt.
 */
UCLASS()
class PROYAVKA_API UInteractionPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void SetPromptText(const FText& NewText);

protected:
	UPROPERTY(meta = (BindWidget))
	UTextBlock* Txt_Prompt = nullptr;
};
