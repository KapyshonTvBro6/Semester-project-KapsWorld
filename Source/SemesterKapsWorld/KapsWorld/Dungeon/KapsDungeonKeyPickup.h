#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KapsWorld/Dungeon/KapsDungeonKeySubsystem.h"
#include "KapsDungeonKeyPickup.generated.h"

class AKapsDungeonEnemySpawn;
class AKapsEnemyBase;
class APawn;
class USphereComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/** Place near a corpse for E interaction, or at a fixed reward spot for a boss defeat. */
UCLASS(Blueprintable)
class SEMESTERKAPSWORLD_API AKapsDungeonKeyPickup : public AActor
{
	GENERATED_BODY()

public:
	AKapsDungeonKeyPickup();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dungeon Key")
	EKapsDungeonKey KeyType = EKapsDungeonKey::Corpse;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Dungeon Key",
		meta = (EditCondition = "KeyType == EKapsDungeonKey::Boss"))
	TObjectPtr<AKapsDungeonEnemySpawn> BossSpawn;

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Dungeon Keys")
	bool TryCollect(APawn* InteractingPawn);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
	virtual void NotifyActorEndOverlap(AActor* OtherActor) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dungeon Key")
	TObjectPtr<USphereComponent> InteractionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dungeon Key")
	TObjectPtr<UStaticMeshComponent> KeyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dungeon Key")
	TObjectPtr<UTextRenderComponent> SearchPrompt;

private:
	UFUNCTION()
	void RefreshPickup();

	UFUNCTION()
	void HandleBossDefeated(AKapsDungeonEnemySpawn* SpawnPoint, AKapsEnemyBase* DefeatedEnemy);

	UFUNCTION()
	void HandleDayUpdated(int32 Day);

	void HandleSearchPressed();
	void StopSearchInput();

	TWeakObjectPtr<APawn> SearchPawn;
	bool bSearchInputBound = false;
	bool bAvailable = false;
};
