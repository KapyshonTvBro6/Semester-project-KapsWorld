// KapsMeleeAIController.cpp
#include "KapsWorld/AI/KapsMeleeAIController.h"

#include "KapsWorld/AI/KapsMeleeEnemy.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"

void AKapsMeleeAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	HomeLocation = InPawn->GetActorLocation();

	GetWorldTimerManager().SetTimer(
		AIUpdateTimer,
		this,
		&AKapsMeleeAIController::UpdateAI,
		UpdateInterval,
		true
	);

	UpdateAI();
}

void AKapsMeleeAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(AIUpdateTimer);
	bIsChasing = false;

	Super::OnUnPossess();
}

void AKapsMeleeAIController::UpdateAI()
{
	AKapsMeleeEnemy* Enemy = Cast<AKapsMeleeEnemy>(GetPawn());

	if (!IsValid(Enemy) || Enemy->IsDead())
	{
		StopMovement();
		ClearFocus(EAIFocusPriority::Gameplay);
		return;
	}

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);

	if (!IsValid(PlayerPawn))
	{
		return;
	}

	if (FVector::DistSquared2D(HomeLocation, PlayerPawn->GetActorLocation()) > FMath::Square(Enemy->PatrolRadius) ||
        FVector::DistSquared2D(HomeLocation, Enemy->GetActorLocation()) > FMath::Square(Enemy->PatrolRadius))
    {
        ClearFocus(EAIFocusPriority::Gameplay);
        if (FVector::DistSquared2D(HomeLocation, Enemy->GetActorLocation()) > FMath::Square(HomeAcceptanceRadius))
            MoveToLocation(HomeLocation, HomeAcceptanceRadius);
        else StopMovement();
        bIsChasing = false;
        return;
    }
    const float DistanceToPlayer =
		FVector::Dist(Enemy->GetActorLocation(), PlayerPawn->GetActorLocation());

	const bool bPlayerInDetectionRange = DistanceToPlayer <= DetectionRange;
	const bool bCanSeePlayer =
		bPlayerInDetectionRange && LineOfSightTo(PlayerPawn);

	const float CurrentTime = GetWorld()->GetTimeSeconds();

    if (CurrentTime<RetreatUntil) return;
    if (bCanSeePlayer)
    {
		LastKnownPlayerLocation = PlayerPawn->GetActorLocation();
		LastSeenPlayerTime = CurrentTime;

		SetFocus(PlayerPawn);

		if (DistanceToPlayer <= Enemy->GetAttackRange())
		{
			StopMovement();
			bIsChasing = false;
            if (Enemy->TryAttack(PlayerPawn))
            {
                const FVector Away=(Enemy->GetActorLocation()-PlayerPawn->GetActorLocation()).GetSafeNormal2D();
                const FVector Point=Enemy->GetActorLocation()+Away*RetreatDistance;
                if (FVector::Dist2D(HomeLocation,Point)<Enemy->PatrolRadius)
                {
                    if (CurrentTime>=NextDash && DashSpeed>0)
                    {
                        Enemy->LaunchCharacter(Away*DashSpeed,true,false);
                        NextDash=CurrentTime+DashCooldown;
                    }
                    MoveToLocation(Point,20.f);
                    RetreatUntil=CurrentTime+.55f;
                }
            }
		}
		else if (!bIsChasing)
		{
            if (CurrentTime>=NextDash && DistanceToPlayer<Enemy->GetAttackRange()+200 && DashSpeed>0)
            {
                Enemy->LaunchCharacter((PlayerPawn->GetActorLocation()-Enemy->GetActorLocation()).GetSafeNormal2D()*DashSpeed,true,false);
                NextDash=CurrentTime+DashCooldown;
            }
            bIsChasing = MoveToActor(PlayerPawn, Enemy->GetAttackRange() * 0.8f, false)
				== EPathFollowingRequestResult::RequestSuccessful;
		}

		return;
	}

	ClearFocus(EAIFocusPriority::Gameplay);
	bIsChasing = false;

	const bool bRecentlySawPlayer =
		CurrentTime - LastSeenPlayerTime <= LostTargetDelay;

	if (bRecentlySawPlayer)
	{
		MoveToLocation(LastKnownPlayerLocation, 80.0f);
		return;
	}

	MoveToLocation(HomeLocation, HomeAcceptanceRadius);
}
