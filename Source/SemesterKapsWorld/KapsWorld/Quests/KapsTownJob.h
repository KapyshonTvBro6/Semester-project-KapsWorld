#pragma once
#include "CoreMinimal.h"
#include "KapsTownJob.generated.h"

UENUM(BlueprintType)
enum class EKapsJobStage : uint8 { Unaccepted, Active, Ready, Paid };

USTRUCT(BlueprintType)
struct FKapsJob
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Id = TEXT("ForgeFirewood");
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName ToolId = TEXT("WoodAxe");
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Title;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText Objective;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName DefeatTarget;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 FirstDay = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 LastDay = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 Objectives = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 MinSilver = 100;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 MaxSilver = 130;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Woodcutting", meta=(ClampMin="0", ClampMax="100")) int32 Trees = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Woodcutting", meta=(ClampMin="1", ClampMax="100")) int32 BundlesPerTree = 6;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Woodcutting", meta=(ClampMin="1")) int32 SplitsPerTree = 6;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Woodcutting", meta=(ClampMin="0.1")) float HoldSeconds = 5.f;
};

USTRUCT(BlueprintType)
struct FKapsWoodcutProgress
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, SaveGame) bool bFelled = false;
    UPROPERTY(BlueprintReadOnly, SaveGame) int32 Splits = 0;
    UPROPERTY(BlueprintReadOnly, SaveGame) int32 Collected = 0;
};

USTRUCT(BlueprintType)
struct FKapsJobProgress
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, SaveGame) EKapsJobStage Stage = EKapsJobStage::Unaccepted;
    UPROPERTY(BlueprintReadOnly, SaveGame) int32 Day = 0;
    UPROPERTY(BlueprintReadOnly, SaveGame) int32 Silver = 0;
    UPROPERTY(BlueprintReadOnly, SaveGame) int32 Progress = 0;
    UPROPERTY(BlueprintReadOnly, SaveGame) int32 Goal = 1;
    UPROPERTY(BlueprintReadOnly, SaveGame) FName ToolId;
    UPROPERTY(BlueprintReadOnly, SaveGame) FText Giver;
    UPROPERTY(BlueprintReadOnly, SaveGame) FText Objective;
    UPROPERTY(BlueprintReadOnly, SaveGame) FName DefeatTarget;
    UPROPERTY(SaveGame) int32 Cycle = 0;
    UPROPERTY(BlueprintReadOnly, SaveGame) int32 Trees = 0;
    UPROPERTY(BlueprintReadOnly, SaveGame) int32 BundlesPerTree = 6;
    UPROPERTY(BlueprintReadOnly, SaveGame) int32 SplitsPerTree = 6;
    UPROPERTY(BlueprintReadOnly, SaveGame) float HoldSeconds = 5.f;
    UPROPERTY(BlueprintReadOnly, SaveGame) bool bCarryingWood = false;
    UPROPERTY(BlueprintReadOnly, SaveGame) TMap<FName, FKapsWoodcutProgress> Woodlots;
};

