#include "KapsWorld/Tavern/KapsNeedsSubsystem.h"

#include "Engine/GameInstance.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "Templates/UnrealTemplate.h"

void UKapsNeedsSubsystem::RestoreNeedsState(const FKapsNeedsState& SavedState)
{
	const float Satiety = FMath::IsFinite(SavedState.Satiety) ? FMath::Clamp(SavedState.Satiety, 0.0f, 100.0f) : 100.0f;
	const float Fatigue = FMath::IsFinite(SavedState.Fatigue) ? FMath::Clamp(SavedState.Fatigue, 0.0f, 100.0f) : 0.0f;
	if (State.Satiety == Satiety && State.Fatigue == Fatigue)
	{
		return;
	}

	State.Satiety = Satiety;
	State.Fatigue = Fatigue;
	OnNeedsChanged.Broadcast();
}

void UKapsNeedsSubsystem::ChangeNeeds(float SatietyDelta, float FatigueDelta)
{
	if (!FMath::IsFinite(SatietyDelta) || !FMath::IsFinite(FatigueDelta))
	{
		return;
	}

	FKapsNeedsState UpdatedState = State;
	UpdatedState.Satiety += FMath::Clamp(SatietyDelta, -100.0f, 100.0f);
	UpdatedState.Fatigue += FMath::Clamp(FatigueDelta, -100.0f, 100.0f);
	RestoreNeedsState(UpdatedState);
}

void UKapsNeedsSubsystem::ResetNeeds()
{
	RestoreNeedsState(FKapsNeedsState());
}

bool UKapsNeedsSubsystem::CanSpendAttackSatiety(float Cost) const
{
	return FMath::IsFinite(Cost) && Cost >= 0.0f && Cost <= State.Satiety;
}

bool UKapsNeedsSubsystem::TrySpendAttackSatiety(float Cost)
{
	if (!CanSpendAttackSatiety(Cost))
	{
		return false;
	}

	ChangeNeeds(-Cost, 0.0f);
	return true;
}

bool UKapsNeedsSubsystem::IsSleepinessHigh() const
{
	return State.Fatigue >= FMath::Clamp(SleepinessWarningThreshold, 0.0f, 100.0f);
}

float UKapsNeedsSubsystem::GetRecoveryFraction() const
{
    float BestThreshold = -1.f;
    float Percent = 0.f;
    for (const FVector2D& Tier : RecoveryTiers)
        if (Tier.X >= 0 && Tier.X <= State.Satiety && Tier.X > BestThreshold)
        {
            BestThreshold = Tier.X;
            Percent = FMath::Clamp(static_cast<float>(Tier.Y), 0.f, 100.f);
        }
    return Percent / 100.f;
}

void UKapsNeedsSubsystem::AdvanceAwakeTime(float DeltaSeconds)
{
	if (DeltaSeconds > 0.0f && SleepinessPerSecond > 0.0f)
	{
		ChangeNeeds(0.0f, DeltaSeconds * SleepinessPerSecond);
	}
}

EKapsMealResult UKapsNeedsSubsystem::TryBuyMeal(int32 SilverPrice)
{
	if (bBuyingMeal || SilverPrice <= 0)
	{
		return EKapsMealResult::Unavailable;
	}

	if (State.Satiety >= 100.0f)
	{
		return EKapsMealResult::AlreadyFull;
	}

	UKapsLootSubsystem* Loot = UGameInstance::GetSubsystem<UKapsLootSubsystem>(GetGameInstance());
	if (!Loot)
	{
		return EKapsMealResult::Unavailable;
	}

	const TGuardValue<bool> Guard(bBuyingMeal, true);
	if (!Loot->TrySpendSilver(SilverPrice))
	{
		return EKapsMealResult::InsufficientSilver;
	}

	FKapsNeedsState UpdatedState = State;
	UpdatedState.Satiety = 100.0f;
	RestoreNeedsState(UpdatedState);
	return EKapsMealResult::Served;
}
