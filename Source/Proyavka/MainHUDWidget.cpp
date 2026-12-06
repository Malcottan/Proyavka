#include "MainHUDWidget.h"

#include "Components/TextBlock.h"
#include "InvestigatorCharacter.h"
#include "Styling/SlateColor.h"

AInvestigatorCharacter* UMainHUDWidget::GetInvestigator() const
{
	return Cast<AInvestigatorCharacter>(GetOwningPlayerPawn());
}

void UMainHUDWidget::BindToInvestigator()
{
	AInvestigatorCharacter* Investigator = GetInvestigator();
	if (BoundInvestigator.Get() == Investigator)
	{
		return;
	}

	if (AInvestigatorCharacter* OldInvestigator = BoundInvestigator.Get())
	{
		OldInvestigator->OnClueProgressUpdated.RemoveDynamic(this, &UMainHUDWidget::HandleClueProgressUpdated);
	}

	if (Investigator)
	{
		Investigator->OnClueProgressUpdated.AddDynamic(this, &UMainHUDWidget::HandleClueProgressUpdated);
	}

	BoundInvestigator = Investigator;
	RefreshCluesProgress();
}

void UMainHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BindToInvestigator();
}

void UMainHUDWidget::NativeDestruct()
{
	if (AInvestigatorCharacter* Investigator = BoundInvestigator.Get())
	{
		Investigator->OnClueProgressUpdated.RemoveDynamic(this, &UMainHUDWidget::HandleClueProgressUpdated);
	}
	BoundInvestigator.Reset();

	Super::NativeDestruct();
}

void UMainHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// На случай, если виджет создан раньше, чем контроллер получил pawn.
	BindToInvestigator();
}

void UMainHUDWidget::HandleClueProgressUpdated(int32 Found, int32 Total)
{
	if (Txt_CluesProgress)
	{
		Txt_CluesProgress->SetText(FText::FromString(
			FString::Printf(TEXT("УЛИКИ: %d / %d"), Found, Total)));
	}
}

void UMainHUDWidget::RefreshCluesProgress()
{
	int32 Found = 0;
	int32 Total = 3;

	if (AInvestigatorCharacter* Investigator = GetInvestigator())
	{
		Found = Investigator->GetDiscoveredCluesCount();
		Total = Investigator->GetTotalCluesOnLevel();
	}

	HandleClueProgressUpdated(Found, Total);
}

void UMainHUDWidget::SetAllCluesFoundMessage()
{
	if (Txt_CluesProgress)
	{
		Txt_CluesProgress->SetText(FText::FromString(TEXT("ВСЕ УЛИКИ СОБРАНЫ — ВЫХОД ОТКРЫТ")));
		Txt_CluesProgress->SetColorAndOpacity(FSlateColor(FLinearColor(0.25f, 1.0f, 0.35f, 1.0f)));
	}
}
