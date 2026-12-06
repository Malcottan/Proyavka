#include "InventoryWidget.h"

#include "Components/Button.h"
#include "InvestigatorCharacter.h"

void UInventoryWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (Btn_Flashlight)
	{
		Btn_Flashlight->OnClicked.AddDynamic(this, &UInventoryWidget::OnFlashlightClicked);
	}
	if (Btn_Camera)
	{
		Btn_Camera->OnClicked.AddDynamic(this, &UInventoryWidget::OnCameraClicked);
	}
	if (Btn_Hands)
	{
		Btn_Hands->OnClicked.AddDynamic(this, &UInventoryWidget::OnHandsClicked);
	}
}

void UInventoryWidget::NativeDestruct()
{
	if (Btn_Flashlight)
	{
		Btn_Flashlight->OnClicked.RemoveDynamic(this, &UInventoryWidget::OnFlashlightClicked);
	}
	if (Btn_Camera)
	{
		Btn_Camera->OnClicked.RemoveDynamic(this, &UInventoryWidget::OnCameraClicked);
	}
	if (Btn_Hands)
	{
		Btn_Hands->OnClicked.RemoveDynamic(this, &UInventoryWidget::OnHandsClicked);
	}

	Super::NativeDestruct();
}

AInvestigatorCharacter* UInventoryWidget::GetInvestigator() const
{
	return Cast<AInvestigatorCharacter>(GetOwningPlayerPawn());
}

void UInventoryWidget::OnFlashlightClicked()
{
	if (AInvestigatorCharacter* Investigator = GetInvestigator())
	{
		Investigator->EquipItem(EHandItem::Flashlight);
		Investigator->CloseInventory();
	}
}

void UInventoryWidget::OnCameraClicked()
{
	if (AInvestigatorCharacter* Investigator = GetInvestigator())
	{
		Investigator->EquipItem(EHandItem::Camera);
		Investigator->CloseInventory();
	}
}

void UInventoryWidget::OnHandsClicked()
{
	if (AInvestigatorCharacter* Investigator = GetInvestigator())
	{
		Investigator->EquipItem(EHandItem::None);
		Investigator->CloseInventory();
	}
}
