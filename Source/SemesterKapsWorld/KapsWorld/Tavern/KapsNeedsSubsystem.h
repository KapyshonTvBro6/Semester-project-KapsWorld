#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KapsNeedsSubsystem.generated.h"

USTRUCT(BlueprintType)
struct FKapsNeedsState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Needs")
	float Satiety = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Needs")
	float Fatigue = 0.0f;
};

UENUM(BlueprintType)
enum class EKapsMealResult : uint8
{
	Served,
	AlreadyFull,
	InsufficientSilver,
	Unavailable
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FKapsNeedsChanged);

UCLASS(Config = Game)
class SEMESTERKAPSWORLD_API UKapsNeedsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "KapsWorld|Needs")
	FKapsNeedsState GetNeedsState() const { return State; }

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Needs")
	void RestoreNeedsState(const FKapsNeedsState& SavedState);

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Needs")
	void ChangeNeeds(float SatietyDelta, float FatigueDelta);

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Needs")
	void ResetNeeds();

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Needs")
	bool CanSpendAttackSatiety(float Cost) const;

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Needs")
	bool TrySpendAttackSatiety(float Cost);

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Needs")
	bool IsSleepinessHigh() const;

    bool IsSatietyLow() const { return State.Satiety < FMath::Clamp(SatietyWarningThreshold, 0.0f, 100.0f); }
    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Needs", meta=(ClampMin="1"))
    float ExhaustedAttackMultiplier = 3.f;
    float AttackCostAtCurrentFatigue(float Cost) const { return State.Fatigue >= 100.f ? Cost * FMath::Max(1.f,ExhaustedAttackMultiplier) : Cost; }

    UPROPERTY(Config, EditAnywhere, Category="Regeneration", meta=(ClampMin="0.1"))
    float RecoveryInterval = 10.f;

    // X is the minimum satiety percentage. Y is the percentage of maximum HP restored.
    UPROPERTY(Config, EditAnywhere, Category="Regeneration")
    TArray<FVector2D> RecoveryTiers = {{80, 5}, {85, 10}, {90, 15}, {95, 20}};

    float GetRecoveryFraction() const;
	void AdvanceAwakeTime(float DeltaSeconds);

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Needs")
	EKapsMealResult TryBuyMeal(int32 SilverPrice);

	UPROPERTY(BlueprintAssignable, Category = "KapsWorld|Needs")
	FKapsNeedsChanged OnNeedsChanged;

private:
	UPROPERTY(Config, meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float SatietyWarningThreshold = 25.0f;

	UPROPERTY(Config, meta = (ClampMin = "0.0"))
	float SleepinessPerSecond = 100.0f / 1200.0f;

	UPROPERTY(Config, meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float SleepinessWarningThreshold = 75.0f;

	FKapsNeedsState State;
	bool bBuyingMeal = false;
};
