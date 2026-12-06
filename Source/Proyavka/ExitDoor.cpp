#include "ExitDoor.h"

#include "Components/StaticMeshComponent.h"
#include "InvestigatorCharacter.h"

AExitDoor::AExitDoor()
{
	PrimaryActorTick.bCanEverTick = false;

	DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
	RootComponent = DoorMesh;

	DoorMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	DoorMesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void AExitDoor::UnlockDoor()
{
	bIsUnlocked = true;
}

void AExitDoor::OnInteract_Implementation(AInvestigatorCharacter* Investigator)
{
	if (bIsUnlocked && Investigator)
	{
		Investigator->CompleteInvestigation();
	}
}

FText AExitDoor::GetInteractPrompt_Implementation() const
{
	return FText::FromString(bIsUnlocked
		? TEXT("Завершить расследование [E]")
		: TEXT("Дверь заперта. Соберите все улики"));
}
