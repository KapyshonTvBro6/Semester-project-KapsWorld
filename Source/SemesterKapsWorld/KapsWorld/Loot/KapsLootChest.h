#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KapsLootChest.generated.h"

class APawn;
class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;

/** Place a chest and give it a stable ID shared with the run's save data. */
UCLASS(Blueprintable)
class SEMESTERKAPSWORLD_API AKapsLootChest : public AActor
{
	GENERATED_BODY()

public:
	AKapsLootChest();
	bool CanCollect(APawn* Pawn) const;

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Loot")
	bool TryOpen(APawn* InteractingPawn);

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Loot")
	bool IsOpen() const { return bIsOpen; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;

	// Use a unique value per chest. Keep it unchanged when moving the actor between maps.
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Loot")
	FName ChestId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0"))
	int32 SilverReward = 10;

	// Catalog ID such as Axe, matching the suffix of a Weapon.Axe pickup.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	FName WeaponReward;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	bool bOpenOnOverlap = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Loot")
	TObjectPtr<USphereComponent> InteractionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Loot")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Loot")
	TObjectPtr<USceneComponent> LidPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Loot")
	TObjectPtr<UStaticMeshComponent> LidMesh;

	UFUNCTION(BlueprintImplementableEvent, Category = "KapsWorld|Loot")
	void OnOpenStateChanged(bool bOpen);

private:
	UFUNCTION()
	void RefreshOpenState();

	bool bIsOpen = false;
};
