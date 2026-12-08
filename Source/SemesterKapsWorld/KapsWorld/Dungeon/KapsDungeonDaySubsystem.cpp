#include "KapsWorld/Dungeon/KapsDungeonDaySubsystem.h"

#include "KapsWorld/Dungeon/KapsDungeonEnemySpawn.h"

FKapsDungeonDayState UKapsDungeonDaySubsystem::MakeNextDayState() const
{
	FKapsDungeonDayState Next = State;
	if (Next.Day < MAX_int32)
	{
		++Next.Day;
		Next.DefeatedEnemies.Reset();
	}
	return Next;
}

bool UKapsDungeonDaySubsystem::AdvanceDay()
{
	if (State.Day == MAX_int32)
	{
		return false;
	}

	RestoreDungeonDayState(MakeNextDayState());
	return true;
}

void UKapsDungeonDaySubsystem::RestoreDungeonDayState(const FKapsDungeonDayState& SavedState)
{
	State = SavedState;
	State.Day = FMath::Max(1, State.Day);
	State.DefeatedEnemies.Remove(NAME_None);
	State.DefeatedBosses.Remove(NAME_None);
	OnDungeonDayUpdated.Broadcast(State.Day);
}

void UKapsDungeonDaySubsystem::ResetDungeonDay()
{
	RestoreDungeonDayState(FKapsDungeonDayState());
}

bool UKapsDungeonDaySubsystem::IsEnemyDefeated(FName SpawnId, bool bBoss) const
{
	return (bBoss ? State.DefeatedBosses : State.DefeatedEnemies).Contains(SpawnId);
}

bool UKapsDungeonDaySubsystem::RegisterSpawn(FName SpawnId, AKapsDungeonEnemySpawn* SpawnPoint)
{
	if (SpawnId.IsNone())
	{
		return false;
	}
	if (const TWeakObjectPtr<AKapsDungeonEnemySpawn>* Existing = RegisteredSpawns.Find(SpawnId);
		Existing && Existing->IsValid() && Existing->Get() != SpawnPoint)
	{
		return false;
	}

	RegisteredSpawns.Add(SpawnId, SpawnPoint);
	return true;
}

void UKapsDungeonDaySubsystem::UnregisterSpawn(FName SpawnId, const AKapsDungeonEnemySpawn* SpawnPoint)
{
	if (const TWeakObjectPtr<AKapsDungeonEnemySpawn>* Existing = RegisteredSpawns.Find(SpawnId);
		Existing && Existing->Get() == SpawnPoint)
	{
		RegisteredSpawns.Remove(SpawnId);
	}
}

void UKapsDungeonDaySubsystem::RecordDefeat(FName SpawnId, bool bBoss)
{
	(bBoss ? State.DefeatedBosses : State.DefeatedEnemies).Add(SpawnId);
}
