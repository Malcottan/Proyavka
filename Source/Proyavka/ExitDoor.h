#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "ExitDoor.generated.h"

class UStaticMeshComponent;
class AInvestigatorCharacter;

/**
 * Выходная дверь уровня. Заперта, пока не собраны все улики.
 */
UCLASS()
class PROYAVKA_API AExitDoor : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:
	AExitDoor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Door")
	UStaticMeshComponent* DoorMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door")
	bool bIsUnlocked = false;

	UFUNCTION(BlueprintCallable, Category = "Door")
	void UnlockDoor();

	// IInteractableInterface
	virtual void OnInteract_Implementation(AInvestigatorCharacter* Investigator) override;
	virtual FText GetInteractPrompt_Implementation() const override;
};
