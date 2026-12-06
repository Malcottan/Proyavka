#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MainHUDWidget.generated.h"

class UTextBlock;
class AInvestigatorCharacter;

/**
 * Минималистичный основной HUD: прогресс найденных улик.
 * WBP_MainHUD наследуется от этого класса и содержит только Txt_CluesProgress.
 */
UCLASS()
class PROYAVKA_API UMainHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void RefreshCluesProgress();

	// Все улики собраны: зелёная надпись про открытый выход.
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetAllCluesFoundMessage();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION()
	void HandleClueProgressUpdated(int32 Found, int32 Total);

	UPROPERTY(meta = (BindWidget))
	UTextBlock* Txt_CluesProgress = nullptr;

	AInvestigatorCharacter* GetInvestigator() const;

	// Привязка к персонажу; повторно вызывается из тика, если pawn появился позже.
	void BindToInvestigator();

	TWeakObjectPtr<AInvestigatorCharacter> BoundInvestigator;
};
