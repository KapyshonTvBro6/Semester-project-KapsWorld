#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/DataTable.h"
#include "KapsDungeonEnemySpawn.generated.h"

class AKapsDungeonEnemySpawn;
class AKapsEnemyBase;
class UKapsDungeonDaySubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKapsActiveEnemyChanged,
	AKapsDungeonEnemySpawn*, SpawnPoint, AKapsEnemyBase*, Enemy);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKapsSpawnEnemyDefeated,
	AKapsDungeonEnemySpawn*, SpawnPoint, AKapsEnemyBase*, DefeatedEnemy);

UCLASS(Blueprintable)
class SEMESTERKAPSWORLD_API AKapsDungeonEnemySpawn : public AActor
{
	GENERATED_BODY()

public:
	AKapsDungeonEnemySpawn();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon Spawn")
	FName SpawnId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon Spawn")
	TSubclassOf<AKapsEnemyBase> EnemyClass;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Dungeon Spawn",meta=(RowType="/Script/SemesterKapsWorld.KapsEnemyRow")) FDataTableRowHandle Profile;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dungeon Spawn", meta=(ClampMin="0.1",ClampMax="10"))
    float HealthMultiplier = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dungeon Spawn|Overrides")
    bool bOverrideHealth = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dungeon Spawn|Overrides", meta=(EditCondition="bOverrideHealth", ClampMin="1"))
    float HealthOverride = 50.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dungeon Spawn|Overrides")
    bool bOverrideDamage = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dungeon Spawn|Overrides", meta=(EditCondition="bOverrideDamage", ClampMin="0"))
    float DamageOverride = 10.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dungeon Spawn|Loot")
    bool bOverrideLoot = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dungeon Spawn|Loot", meta=(EditCondition="bOverrideLoot", ClampMin="0"))
    int32 MinSilver = 2;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dungeon Spawn|Loot", meta=(EditCondition="bOverrideLoot", ClampMin="0"))
    int32 MaxSilver = 6;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dungeon Spawn|Loot", meta=(EditCondition="bOverrideLoot", ToolTip="Row name in DT_Swords, including bows."))
    FName WeaponReward;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dungeon Spawn|Loot", meta=(EditCondition="bOverrideLoot", ClampMin="0", ClampMax="100", Units="%"))
    float WeaponChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon Spawn",
		meta = (ToolTip = "Never respawn after defeat. KapsBossEnemy subclasses are always treated as bosses."))
	bool bIsBoss = false;

	UFUNCTION(BlueprintPure, Category = "Dungeon Spawn")
	AKapsEnemyBase* GetActiveEnemy() const;

	UFUNCTION(BlueprintPure, Category = "Dungeon Spawn")
	bool IsAliveForEncounter() const;

	UPROPERTY(BlueprintAssignable, Category = "Dungeon Spawn")
	FKapsActiveEnemyChanged OnActiveEnemyChanged;

	UPROPERTY(BlueprintAssignable, Category = "Dungeon Spawn")
	FKapsSpawnEnemyDefeated OnEnemyDefeated;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void RefreshEnemy(int32 Day);

	UFUNCTION()
	void HandleEnemyDied(AActor* Enemy);

	UFUNCTION()
	void HandleEnemyDestroyed(AActor* Enemy);

	bool CountsAsBoss() const;
	void RemoveActiveEnemy();

	UPROPERTY(Transient)
	TObjectPtr<UKapsDungeonDaySubsystem> DaySubsystem;

	UPROPERTY(Transient)
	TObjectPtr<AKapsEnemyBase> ActiveEnemy;

	bool bSpawnRegistered = false;
};
