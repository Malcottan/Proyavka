#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "FilmPickup.generated.h"

class UStaticMeshComponent;
class AInvestigatorCharacter;

/**
 * Подбираемая кассета с плёнкой. Даёт ShotsAmount кадров и уничтожается.
 */
UCLASS()
class PROYAVKA_API AFilmPickup : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:
	AFilmPickup();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Film")
	UStaticMeshComponent* MeshComp;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Film")
	int32 ShotsAmount = 6;

	// IInteractableInterface
	virtual void OnInteract_Implementation(AInvestigatorCharacter* Investigator) override;
	virtual FText GetInteractPrompt_Implementation() const override;
};
