#include "KapsWorld/Dungeon/KapsDungeonKeyGate.h"

#include "Engine/GameInstance.h"
#include "KapsWorld/Dungeon/KapsDungeonKeySubsystem.h"

void AKapsDungeonKeyGate::BeginPlay()
{
	Super::BeginPlay();
	if (UKapsDungeonKeySubsystem* Keys = UGameInstance::GetSubsystem<UKapsDungeonKeySubsystem>(GetGameInstance()))
	{
		Keys->OnKeysChanged.AddDynamic(this, &AKapsDungeonKeyGate::RefreshGate);
	}
	RefreshGate();
}

void AKapsDungeonKeyGate::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UKapsDungeonKeySubsystem* Keys = UGameInstance::GetSubsystem<UKapsDungeonKeySubsystem>(GetGameInstance()))
	{
		Keys->OnKeysChanged.RemoveDynamic(this, &AKapsDungeonKeyGate::RefreshGate);
	}
	Super::EndPlay(EndPlayReason);
}

void AKapsDungeonKeyGate::RefreshGate()
{
	const UKapsDungeonKeySubsystem* Keys = UGameInstance::GetSubsystem<UKapsDungeonKeySubsystem>(GetGameInstance());
	SetCombatLocked(!Keys || !Keys->HasBothKeys());
}
