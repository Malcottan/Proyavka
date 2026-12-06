#include "InteractionPromptWidget.h"

#include "Components/TextBlock.h"

void UInteractionPromptWidget::SetPromptText(const FText& NewText)
{
	if (Txt_Prompt)
	{
		Txt_Prompt->SetText(NewText);
	}
}
