#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KapsDungeonDaySubsystem.generated.h"

class AKapsDungeonEnemySpawn;

USTRUCT(BlueprintType)
struct SEMESTERKAPSWORLD_API FKapsDungeonDayState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Dungeon")
	int32 Day = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Dungeon")
	TSet<FName> DefeatedEnemies;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Dungeon")
	TSet<FName> DefeatedBosses;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKapsDungeonDayUpdated, int32, Day);

UCLASS()
class SEMESTERKAPSWORLD_API UKapsDungeonDaySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "KapsWorld|Dungeon Day")
	int32 GetDay() const { return State.Day; }

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Dungeon Day")
	FKapsDungeonDayState GetDungeonDayState() const { return State; }

	// The tavern can save this candidate before applying it to the live run.
	UFUNCTION(BlueprintPure, Category = "KapsWorld|Dungeon Day")
	FKapsDungeonDayState MakeNextDayState() const;

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Dungeon Day")
	bool AdvanceDay();

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Dungeon Day")
	void RestoreDungeonDayState(const FKapsDungeonDayState& SavedState);

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Dungeon Day")
	void ResetDungeonDay();

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Dungeon Day")
	bool IsEnemyDefeated(FName SpawnId, bool bBoss) const;

	UPROPERTY(BlueprintAssignable, Category = "KapsWorld|Dungeon Day")
	FKapsDungeonDayUpdated OnDungeonDayUpdated;

private:
	friend class AKapsDungeonEnemySpawn;

	bool RegisterSpawn(FName SpawnId, AKapsDungeonEnemySpawn* SpawnPoint);
	void UnregisterSpawn(FName SpawnId, const AKapsDungeonEnemySpawn* SpawnPoint);
	void RecordDefeat(FName SpawnId, bool bBoss);

	FKapsDungeonDayState State;
	TMap<FName, TWeakObjectPtr<AKapsDungeonEnemySpawn>> RegisteredSpawns;
};
