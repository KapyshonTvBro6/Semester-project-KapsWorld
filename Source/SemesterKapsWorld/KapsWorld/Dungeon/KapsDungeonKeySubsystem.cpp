#include "KapsWorld/Dungeon/KapsDungeonKeySubsystem.h"

bool UKapsDungeonKeySubsystem::HasKey(EKapsDungeonKey Key) const
{
	switch (Key)
	{
	case EKapsDungeonKey::Corpse:
		return State.bHasCorpseKey;
	case EKapsDungeonKey::Boss:
		return State.bHasBossKey;
	default:
		return false;
	}
}

bool UKapsDungeonKeySubsystem::TryGrantKey(EKapsDungeonKey Key)
{
	if (HasKey(Key))
	{
		return false;
	}

	FKapsDungeonKeyState Updated = State;
	switch (Key)
	{
	case EKapsDungeonKey::Corpse:
		Updated.bHasCorpseKey = true;
		break;
	case EKapsDungeonKey::Boss:
		Updated.bHasBossKey = true;
		break;
	default:
		return false;
	}
	RestoreKeyState(Updated);
	return true;
}

void UKapsDungeonKeySubsystem::RestoreKeyState(const FKapsDungeonKeyState& SavedState)
{
	if (State.bHasBossKey != SavedState.bHasBossKey || State.bHasCorpseKey != SavedState.bHasCorpseKey)
	{
		State = SavedState;
		OnKeysChanged.Broadcast();
	}
}

void UKapsDungeonKeySubsystem::ResetKeys()
{
	RestoreKeyState(FKapsDungeonKeyState());
}
