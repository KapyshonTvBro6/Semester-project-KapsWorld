#pragma once

#include "KapsWorld/Dungeon/KapsCombatDoor.h"
#include "KapsDungeonKeyGate.generated.h"

/** Place the gate before the elixir. It opens automatically when both keys are present. */
UCLASS(Blueprintable)
class SEMESTERKAPSWORLD_API AKapsDungeonKeyGate : public AKapsCombatDoor
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void RefreshGate();
};
