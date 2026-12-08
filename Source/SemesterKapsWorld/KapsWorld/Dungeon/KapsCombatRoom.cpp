#include "KapsWorld/Dungeon/KapsCombatRoom.h"

#include "Components/BoxComponent.h"
#include "GameFramework/Pawn.h"
#include "KapsWorld/AI/KapsEnemyBase.h"
#include "KapsWorld/Dungeon/KapsCombatDoor.h"
#include "KapsWorld/Dungeon/KapsDungeonEnemySpawn.h"

AKapsCombatRoom::AKapsCombatRoom()
{
	EntryTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("EntryTrigger"));
	SetRootComponent(EntryTrigger);
	EntryTrigger->InitBoxExtent(FVector(180.0, 180.0, 110.0));
	EntryTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	EntryTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	EntryTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	EntryTrigger->SetGenerateOverlapEvents(true);
}

void AKapsCombatRoom::BeginPlay()
{
	Super::BeginPlay();

	for (AKapsDungeonEnemySpawn* SpawnPoint : EnemySpawns)
	{
		if (IsValid(SpawnPoint))
		{
			SpawnPoint->OnActiveEnemyChanged.AddUniqueDynamic(this, &AKapsCombatRoom::HandleActiveEnemyChanged);
			HandleActiveEnemyChanged(SpawnPoint, SpawnPoint->GetActiveEnemy());
		}
	}

	EntryTrigger->OnComponentBeginOverlap.AddDynamic(this, &AKapsCombatRoom::HandleEntryOverlap);
}

void AKapsCombatRoom::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (AKapsDungeonEnemySpawn* SpawnPoint : EnemySpawns)
	{
		if (IsValid(SpawnPoint))
		{
			SpawnPoint->OnActiveEnemyChanged.RemoveDynamic(this, &AKapsCombatRoom::HandleActiveEnemyChanged);
		}
	}

	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		SetEncounterActive(false);
	}
	Super::EndPlay(EndPlayReason);
}

bool AKapsCombatRoom::TryStartEncounter()
{
	if (bEncounterActive || !HasLivingEnemies())
	{
		return false;
	}

	SetEncounterActive(true);
    for (AKapsDungeonEnemySpawn* Spawn : EnemySpawns)
    {
        AKapsEnemyBase* Enemy = IsValid(Spawn) ? Spawn->GetActiveEnemy() : nullptr;
        if (IsValid(Enemy) && !Enemy->IsDead() && !Enemy->GetController()) Enemy->SpawnDefaultController();
    }
	return true;
}

void AKapsCombatRoom::HandleEntryOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (Pawn && Pawn->IsPlayerControlled())
	{
		TryStartEncounter();
	}
}

void AKapsCombatRoom::HandleActiveEnemyChanged(AKapsDungeonEnemySpawn* SpawnPoint, AKapsEnemyBase* Enemy)
{
	if (!bEncounterActive && IsValid(Enemy) && !Enemy->IsDead() && Enemy->GetController())
    {
        Enemy->DetachFromControllerPendingDestroy();
    }
    if (bEncounterActive && !HasLivingEnemies())
	{
		SetEncounterActive(false);
	}
}

bool AKapsCombatRoom::HasLivingEnemies() const
{
	for (const AKapsDungeonEnemySpawn* SpawnPoint : EnemySpawns)
	{
		if (IsValid(SpawnPoint) && SpawnPoint->IsAliveForEncounter())
		{
			return true;
		}
	}
	return false;
}

void AKapsCombatRoom::SetEncounterActive(bool bActive)
{
	if (bEncounterActive == bActive)
	{
		return;
	}

	bEncounterActive = bActive;
	for (AKapsCombatDoor* Door : Doors)
	{
		if (IsValid(Door))
		{
			Door->SetCombatLocked(bActive);
		}
	}
	OnEncounterActiveChanged.Broadcast(bActive);
}
