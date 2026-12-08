#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KapsWorld/Quests/KapsTownJob.h"
#include "KapsSideQuestSubsystem.generated.h"

UENUM(BlueprintType)
enum class EKapsSideQuestStage : uint8
{
	Available,
	Accepted,
	TokenFound,
	Completed
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKapsSideQuestChanged, EKapsSideQuestStage, Stage);

/** Runtime state for the guild courier quest. The checkpoint owns disk persistence. */
UCLASS()
class SEMESTERKAPSWORLD_API UKapsSideQuestSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "KapsWorld|Side Quest")
    EKapsSideQuestStage GetStage() const { return Stage; }
    UFUNCTION(BlueprintCallable, Category="Town Missions") FKapsJobProgress PrepareJob(const FKapsJob& Job);
    UFUNCTION(BlueprintPure, Category="Town Missions") FKapsJobProgress GetJob(FName Id) const { return Jobs.FindRef(Id); }
    UFUNCTION(BlueprintCallable, Category="Town Missions") bool AcceptJob(const FKapsJob& Job);
    UFUNCTION(BlueprintCallable, Category="Town Missions") bool RecordObjective(FName Id);
    UFUNCTION(BlueprintCallable, Category="Town Missions") bool ClaimJob(FName Id);
    UFUNCTION(BlueprintPure, Category="Town Missions") bool HasToolEquipped(ACharacter* Player, FName ToolId) const;
    const TMap<FName,FKapsJobProgress>& GetJobs() const { return Jobs; }
    int32 GetJobSeed();
    void RestoreJobs(const TMap<FName,FKapsJobProgress>& Saved, int32 Seed);

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Side Quest")
	bool HasGuildRecommendation() const { return Stage == EKapsSideQuestStage::Completed; }

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Side Quest")
	FText GetGuildDialogue() const;

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Side Quest")
	FText GetTurnInReply() const;

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Side Quest")
	FText GetElixirEpilogue() const;

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Side Quest")
	bool TryAccept();

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Side Quest")
	bool TryCollectToken();

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Side Quest")
	bool TryTurnIn();

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Side Quest")
	void RestoreStage(EKapsSideQuestStage SavedStage);

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Side Quest")
	void ResetForNewRun();

	UPROPERTY(BlueprintAssignable, Category = "KapsWorld|Side Quest")
	FKapsSideQuestChanged OnStageChanged;

private:
	bool TryAdvance(EKapsSideQuestStage Expected, EKapsSideQuestStage Next);

    TMap<FName,FKapsJobProgress> Jobs;
    int32 JobSeed = 0;
	EKapsSideQuestStage Stage = EKapsSideQuestStage::Available;
};
