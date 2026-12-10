#include "KapsWorld/AI/KapsDashEnemy.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Engine/OverlapResult.h"

AKapsDashEnemy::AKapsDashEnemy()
{
    GetCharacterMovement()->MaxWalkSpeed = MovementSpeed;
}

void AKapsDashEnemy::BeginPlay()
{
    Super::BeginPlay();

    GetCharacterMovement()->MaxWalkSpeed = MovementSpeed;
}

bool AKapsDashEnemy::CanStartDash() const
{
    return !IsDead() && !bIsDashing && !bDashOnCooldown;
}

bool AKapsDashEnemy::StartDash(AActor* Target)
{
    if (!CanStartDash() || !IsValid(Target))
    {
        return false;
    }

    DashTarget = Target;
    bIsDashing = true;
    bDashOnCooldown = true;

    DashDirection =
        Target->GetActorLocation() - GetActorLocation();

    DashDirection.Z = 0.0f;
    DashDirection.Normalize();

    SetActorRotation(DashDirection.Rotation());

    GetWorldTimerManager().SetTimer(
        WindupTimer,
        this,
        &AKapsDashEnemy::PerformDash,
        WindupDuration,
        false
    );

    return true;
}

void AKapsDashEnemy::PerformDash()
{
    if (IsDead() || !bIsDashing)
    {
        return;
    }

    LaunchCharacter(DashDirection * DashSpeed, true, false);

    GetWorldTimerManager().SetTimer(
        DashTimer,
        this,
        &AKapsDashEnemy::EndDash,
        DashDuration,
        false
    );
}

void AKapsDashEnemy::EndDash()
{
    if (IsDead() || !bIsDashing)
    {
        return;
    }

    GetCharacterMovement()->StopMovementImmediately();

    TArray<FOverlapResult> Targets;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(KapsDashImpact), false, this);
    GetWorld()->OverlapMultiByObjectType(Targets, GetActorLocation(), FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(DashHitRange), Query);
    TSet<AActor*> Damaged;
    for (const FOverlapResult& Overlap : Targets)
    {
        APawn* Victim = Cast<APawn>(Overlap.GetActor());
        if (!Victim || Victim == this || Damaged.Contains(Victim)) continue;
        FHitResult Block;
        if (GetWorld()->LineTraceSingleByChannel(Block, GetActorLocation(), Victim->GetActorLocation(), ECC_Visibility, Query)
            && Block.GetActor() != Victim) continue;
        Damaged.Add(Victim);
        UGameplayStatics::ApplyDamage(Victim, ResolveAttackDamage(DashDamage), GetController(), this, nullptr);
    }

    bIsDashing = false;

    if (!IsDead())
    {
        GetWorldTimerManager().SetTimer(
            CooldownTimer,
            this,
            &AKapsDashEnemy::ResetDashCooldown,
            DashCooldown,
            false
        );
    }
}

void AKapsDashEnemy::ResetDashCooldown()
{
    bDashOnCooldown = false;
}
