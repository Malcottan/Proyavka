#include "CameraViewfinderWidget.h"

#include "Components/TextBlock.h"
#include "InvestigatorCharacter.h"
#include "Styling/SlateColor.h"

AInvestigatorCharacter* UCameraViewfinderWidget::GetInvestigator() const
{
	return Cast<AInvestigatorCharacter>(GetOwningPlayerPawn());
}

void UCameraViewfinderWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	AInvestigatorCharacter* Investigator = GetInvestigator();
	if (!Investigator)
	{
		return;
	}

	if (Txt_Zoom)
	{
		Txt_Zoom->SetText(FText::FromString(
			FString::Printf(TEXT("ZOOM: %.1fx"), Investigator->CurrentZoomMultiplier)));
		Txt_Zoom->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.95f, 1.0f, 1.0f)));
	}

	if (Txt_UVFlash)
	{
		const bool bUVOn = Investigator->bUVFlashEnabled;
		Txt_UVFlash->SetText(FText::FromString(
			bUVOn ? TEXT("UV FLASH [R]: ON") : TEXT("UV FLASH [R]: OFF")));
		Txt_UVFlash->SetColorAndOpacity(FSlateColor(
			bUVOn ? FLinearColor(0.72f, 0.35f, 1.0f, 1.0f) : FLinearColor(0.55f, 0.55f, 0.55f, 1.0f)));
	}

	if (Txt_Focus)
	{
		// Дальномер в стиле Nikon: дистанция в метрах и ASCII-полоска-подсказка,
		// в какую сторону крутить фокус (Q — ближе, E — дальше, как в IMC_Default).
		const float CurrentFocus = Investigator->GetCurrentFocusDistance();
		const float TargetFocus = Investigator->GetTargetFocusDistance();
		const float CurrentMeters = CurrentFocus / 100.0f;

		if (Investigator->bIsInFocus)
		{
			const FString FocusText = FString::Printf(
				TEXT("%.1fm    [  o  ] FOCUS OK"), CurrentMeters);
			Txt_Focus->SetText(FText::FromString(FocusText));
			Txt_Focus->SetColorAndOpacity(FSlateColor(FLinearColor(0.25f, 1.0f, 0.35f, 1.0f)));
		}
		else
		{
			const float Delta = CurrentFocus - TargetFocus;
			const int32 Bars = FMath::Clamp(FMath::CeilToInt(FMath::Abs(Delta) / 90.0f), 1, 4);

			// Delta > 0 — фокус дальше цели, нужно приблизить (Q).
			// Delta < 0 — фокус ближе цели, нужно отдалить (E).
			const bool bNeedCloser = Delta > 0.0f;
			const TCHAR* Arrow = bNeedCloser ? TEXT("<") : TEXT(">");

			FString BarString;
			for (int32 Index = 0; Index < Bars; ++Index)
			{
				BarString += Arrow;
			}

			const FString FocusText = bNeedCloser
				? FString::Printf(TEXT("[Q] %s ( o )    %.1fm"), *BarString, CurrentMeters)
				: FString::Printf(TEXT("%.1fm    ( o ) %s [E]"), CurrentMeters, *BarString);

			Txt_Focus->SetText(FText::FromString(FocusText));
			Txt_Focus->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.72f, 0.1f, 1.0f)));
		}
	}

	if (Txt_Shots)
	{
		const FString ShotsText = Investigator->IsFilmInfinite()
			? FString(TEXT("FILM: ∞  [LMB]"))
			: FString::Printf(TEXT("FILM: %d / %d  [LMB]"), Investigator->GetCurrentFilmShots(), Investigator->GetMaxFilmShots());
		Txt_Shots->SetText(FText::FromString(ShotsText));
		Txt_Shots->SetColorAndOpacity(FSlateColor(FLinearColor(0.9f, 0.9f, 0.85f, 1.0f)));
	}
}
