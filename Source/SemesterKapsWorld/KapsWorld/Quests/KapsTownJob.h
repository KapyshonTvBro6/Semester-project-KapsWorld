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
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 FirstDay = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 LastDay = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 Objectives = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 MinSilver = 100;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1")) int32 MaxSilver = 130;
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
};

