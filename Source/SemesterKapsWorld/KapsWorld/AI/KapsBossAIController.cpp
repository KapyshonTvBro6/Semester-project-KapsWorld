#include "KapsWorld/AI/KapsBossAIController.h"

#include "KapsWorld/AI/KapsBossEnemy.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

void AKapsBossAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	HomeLocation = InPawn->GetActorLocation();

	GetWorldTimerManager().SetTimer(
		AIUpdateTimer,
		this,
		&AKapsBossAIController::UpdateAI,
		UpdateInterval,
		true
	);
}

void AKapsBossAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(AIUpdateTimer);
	Super::OnUnPossess();
}

void AKapsBossAIController::UpdateAI()
{
	AKapsBossEnemy* Boss = Cast<AKapsBossEnemy>(GetPawn());

	if (!IsValid(Boss) || Boss->IsDead())
	{
		StopMovement();
		ClearFocus(EAIFocusPriority::Gameplay);
		return;
	}

    if (Boss->IsCommitted()) { StopMovement();return; }
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);

	if (!IsValid(PlayerPawn))
	{
		return;
	}

	if (FVector::DistSquared2D(HomeLocation, PlayerPawn->GetActorLocation()) > FMath::Square(Boss->PatrolRadius) ||
        FVector::DistSquared2D(HomeLocation, Boss->GetActorLocation()) > FMath::Square(Boss->PatrolRadius))
    {
        ClearFocus(EAIFocusPriority::Gameplay);
        if (FVector::DistSquared2D(HomeLocation, Boss->GetActorLocation()) > FMath::Square(HomeAcceptanceRadius))
            MoveToLocation(HomeLocation, HomeAcceptanceRadius);
        else StopMovement();

        return;
    }
    const float DistanceToPlayer = FVector::Dist2D(
		Boss->GetActorLocation(),
		PlayerPawn->GetActorLocation()
	);

	const bool bCanSeePlayer = DistanceToPlayer <= DetectionRange &&
		LineOfSightTo(PlayerPawn);

	const float CurrentTime = GetWorld()->GetTimeSeconds();

	if (bCanSeePlayer)
	{
		LastKnownPlayerLocation = PlayerPawn->GetActorLocation();
		LastSeenPlayerTime = CurrentTime;
		SetFocus(PlayerPawn);

		if (DistanceToPlayer > Boss->HeavyReach)
		{
			MoveToActor(PlayerPawn, Boss->HeavyReach * 0.8f, false);
			return;
		}

        StopMovement();
        Boss->BeginHeavyAttack(PlayerPawn);
		return;
	}

	ClearFocus(EAIFocusPriority::Gameplay);

	if (CurrentTime - LastSeenPlayerTime <= LostTargetDelay)
	{
		MoveToLocation(LastKnownPlayerLocation, 80.0f);
		return;
	}

	MoveToLocation(HomeLocation, HomeAcceptanceRadius);
}
