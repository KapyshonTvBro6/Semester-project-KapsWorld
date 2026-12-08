#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KapsDungeonKeySubsystem.generated.h"

UENUM(BlueprintType)
enum class EKapsDungeonKey : uint8
{
	Corpse,
	Boss
};

USTRUCT(BlueprintType)
struct SEMESTERKAPSWORLD_API FKapsDungeonKeyState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Dungeon Keys")
	bool bHasBossKey = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Dungeon Keys")
	bool bHasCorpseKey = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FKapsDungeonKeysChanged);

UCLASS()
class SEMESTERKAPSWORLD_API UKapsDungeonKeySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "KapsWorld|Dungeon Keys")
	FKapsDungeonKeyState GetKeyState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Dungeon Keys")
	bool HasKey(EKapsDungeonKey Key) const;

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Dungeon Keys")
	bool HasBothKeys() const { return State.bHasBossKey && State.bHasCorpseKey; }

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Dungeon Keys")
	void RestoreKeyState(const FKapsDungeonKeyState& SavedState);

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Dungeon Keys")
	void ResetKeys();

	UPROPERTY(BlueprintAssignable, Category = "KapsWorld|Dungeon Keys")
	FKapsDungeonKeysChanged OnKeysChanged;

private:
	friend class AKapsDungeonKeyPickup;

	bool TryGrantKey(EKapsDungeonKey Key);

	FKapsDungeonKeyState State;
};
