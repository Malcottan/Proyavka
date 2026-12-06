#include "LevelCompleteWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "InvestigatorCharacter.h"
#include "Kismet/GameplayStatics.h"

void ULevelCompleteWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (Btn_Restart)
	{
		Btn_Restart->OnClicked.AddDynamic(this, &ULevelCompleteWidget::OnRestartClicked);
	}

	if (Txt_Summary)
	{
		int32 Found = 0;
		int32 Total = 0;

		if (AInvestigatorCharacter* Investigator = Cast<AInvestigatorCharacter>(GetOwningPlayerPawn()))
		{
			Found = Investigator->GetDiscoveredCluesCount();
			Total = Investigator->GetTotalCluesOnLevel();
		}

		Txt_Summary->SetText(FText::FromString(FString::Printf(
			TEXT("РАССЛЕДОВАНИЕ ЗАВЕРШЕНО\nСобрано улик: %d / %d"), Found, Total)));
	}
}

void ULevelCompleteWidget::OnRestartClicked()
{
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	if (!LevelName.IsEmpty())
	{
		UGameplayStatics::OpenLevel(this, FName(*LevelName));
	}
}
