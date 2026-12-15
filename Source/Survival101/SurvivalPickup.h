#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurvivalPickup.generated.h"

/** Place in a level or derive a Blueprint to customize the mesh and contents. */
UCLASS()
class ASurvivalPickup : public AActor
{
	GENERATED_BODY()

public:
	ASurvivalPickup();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	bool CanReach(const APawn* Collector) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Pickup")
	TObjectPtr<class USphereComponent> Proximity;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Pickup")
	TObjectPtr<class UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="Pickup", meta=(ExposeOnSpawn="true"))
	FName ItemId = TEXT("Wood");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="Pickup", meta=(ClampMin="1", ExposeOnSpawn="true"))
	int32 Quantity = 1;
};
