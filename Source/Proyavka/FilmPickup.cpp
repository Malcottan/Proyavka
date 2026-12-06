#include "FilmPickup.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "InvestigatorCharacter.h"

AFilmPickup::AFilmPickup()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComp"));
	RootComponent = MeshComp;

	MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComp->SetCollisionResponseToAllChannels(ECR_Block);
	MeshComp->SetGenerateOverlapEvents(false);
}

void AFilmPickup::OnInteract_Implementation(AInvestigatorCharacter* Investigator)
{
	if (Investigator)
	{
		Investigator->AddFilmShots(ShotsAmount);

		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.5f, FColor::Cyan,
				FString::Printf(TEXT("Подобрана кассета: +%d кадров"), ShotsAmount));
		}
	}

	Destroy();
}

FText AFilmPickup::GetInteractPrompt_Implementation() const
{
	return FText::FromString(FString::Printf(TEXT("Кассета с плёнкой (+%d кадров) [E]"), ShotsAmount));
}
