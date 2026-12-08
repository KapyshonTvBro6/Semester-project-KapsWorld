#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "KapsWorld/Dungeon/KapsDungeonDaySubsystem.h"
#include "KapsWorld/Dungeon/KapsDungeonKeySubsystem.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "KapsWorld/Quests/KapsSideQuestSubsystem.h"
#include "KapsWorld/Tavern/KapsNeedsSubsystem.h"
#include "KapsCheckpointSave.generated.h"

UCLASS()
class SEMESTERKAPSWORLD_API UKapsCheckpointSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame) int32 Version = 0;
	UPROPERTY(SaveGame) int64 Revision = 0;
	UPROPERTY(SaveGame) FName MapPackage;
	UPROPERTY(SaveGame) FTransform RespawnTransform;
	UPROPERTY(SaveGame) float Health = 100.0f;
	UPROPERTY(SaveGame) float MaxHealth = 100.0f;
	UPROPERTY(SaveGame) int32 WeaponSlot = INDEX_NONE;
	UPROPERTY(SaveGame) FKapsDungeonDayState Dungeon;
	UPROPERTY(SaveGame) FKapsDungeonKeyState Keys;
	UPROPERTY(SaveGame) FKapsLootState Loot;
	UPROPERTY(SaveGame) EKapsSideQuestStage SideQuest = EKapsSideQuestStage::Available;
    UPROPERTY(SaveGame) int32 JobSeed = 0;
    UPROPERTY(SaveGame) TMap<FName,FKapsJobProgress> Jobs;
	UPROPERTY(SaveGame) FKapsNeedsState Needs;
};
