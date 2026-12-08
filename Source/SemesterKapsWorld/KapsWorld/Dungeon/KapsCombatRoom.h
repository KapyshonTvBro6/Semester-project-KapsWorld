#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KapsCombatRoom.generated.h"

class AKapsCombatDoor;
class AKapsDungeonEnemySpawn;
class AKapsEnemyBase;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKapsEncounterActiveChanged, bool, bActive);

/** Trigger inside a room that controls its combat doors until the active enemies die. */
UCLASS(Blueprintable)
class SEMESTERKAPSWORLD_API AKapsCombatRoom : public AActor
{
	GENERATED_BODY()

public:
	AKapsCombatRoom();

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Combat")
	bool TryStartEncounter();

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Combat")
	bool IsEncounterActive() const { return bEncounterActive; }

	UPROPERTY(BlueprintAssignable, Category = "KapsWorld|Combat")
	FKapsEncounterActiveChanged OnEncounterActiveChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KapsWorld|Combat")
	TObjectPtr<UBoxComponent> EntryTrigger;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "KapsWorld|Combat")
	TArray<TObjectPtr<AKapsDungeonEnemySpawn>> EnemySpawns;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "KapsWorld|Combat")
	TArray<TObjectPtr<AKapsCombatDoor>> Doors;

private:
	UFUNCTION()
	void HandleEntryOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandleActiveEnemyChanged(AKapsDungeonEnemySpawn* SpawnPoint, AKapsEnemyBase* Enemy);

	bool HasLivingEnemies() const;
	void SetEncounterActive(bool bActive);

	bool bEncounterActive = false;
};
