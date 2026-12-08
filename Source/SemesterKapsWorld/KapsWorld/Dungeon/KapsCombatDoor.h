#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KapsCombatDoor.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKapsCombatDoorLockChanged, bool, bLocked);

/** Place this across an entrance controlled by one combat room. */
UCLASS(Blueprintable)
class SEMESTERKAPSWORLD_API AKapsCombatDoor : public AActor
{
	GENERATED_BODY()

public:
	AKapsCombatDoor();

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Combat")
	void SetCombatLocked(bool bLocked);

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Combat")
	bool IsCombatLocked() const { return bCombatLocked; }

	UPROPERTY(BlueprintAssignable, Category = "KapsWorld|Combat")
	FKapsCombatDoorLockChanged OnDoorLockChanged;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KapsWorld|Combat")
	TObjectPtr<UBoxComponent> Barrier;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KapsWorld|Combat")
	TObjectPtr<UStaticMeshComponent> DoorMesh;

private:
	bool bCombatLocked = false;
};
