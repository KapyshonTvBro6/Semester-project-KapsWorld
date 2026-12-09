#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KapsCheckpointSubsystem.generated.h"

class ACharacter;
class UKapsCheckpointSave;
class UWorld;

UCLASS()
class SEMESTERKAPSWORLD_API UKapsCheckpointSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Checkpoint")
	bool TrySleep(ACharacter* Player, const FTransform& RespawnTransform);

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Checkpoint")
	bool HasCheckpoint() const;

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Checkpoint")
	bool TryLoadCheckpoint();

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Checkpoint")
	void StartNewRun();

	/** Called by the gameplay screen when the new map has a possessed, initialized character. */
	static void EquipPlayerSlot(ACharacter& Player, int32 Slot);
    UFUNCTION(BlueprintCallable, Category="KapsWorld|Travel")
    bool Travel(ACharacter* Player, FName Destination, FName ArrivalTag = NAME_None);
	void ApplyPendingPlayerState(ACharacter* Player);

private:
	UKapsCheckpointSave* FindLastCheckpoint(int32& SlotIndex) const;
	FString GetSlotName(int32 SlotIndex) const;
	void ApplyRunState(const UKapsCheckpointSave& Saved) const;

	UPROPERTY(Transient)
	TObjectPtr<UKapsCheckpointSave> PendingPlayerState;

	TWeakObjectPtr<UWorld> RestoreSourceWorld;
	bool bArriveAtPlayerStart = false;
	FName PendingArrivalTag;
	bool bCheckpointBusy = false;
};
