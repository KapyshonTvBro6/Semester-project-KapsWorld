#include "KapsWorld/AI/KapsBossEnemy.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "KapsWorld/AI/KapsEnemyProjectile.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "KapsWorld/UI/KapsDemoFlow.h"

AKapsBossEnemy::AKapsBossEnemy()
{
	GetCharacterMovement()->MaxWalkSpeed = PhaseOneMoveSpeed;
	ProjectileClass = AKapsEnemyProjectile::StaticClass();
	MaxHealth = 500.0f;
}

void AKapsBossEnemy::BeginPlay()
{
	Super::BeginPlay();
	GetCharacterMovement()->MaxWalkSpeed = PhaseOneMoveSpeed;
}

float AKapsBossEnemy::TakeDamage(
	float DamageAmount,
	FDamageEvent const& DamageEvent,
	AController* EventInstigator,
	AActor* DamageCauser
)
{
	const float AppliedDamage = Super::TakeDamage(
		DamageAmount,
		DamageEvent,
		EventInstigator,
		DamageCauser
	);

	if (!bIsPhaseTwo && !IsDead() &&
		GetHealthPercent() <= PhaseTwoHealthPercent)
	{
		EnterPhaseTwo();
	}

	return AppliedDamage;
}

void AKapsBossEnemy::ApplyProfile(const FKapsEnemyRow& Row)
{
    Super::ApplyProfile(Row);
    HeavyDamage=Row.Damage; HeavyReach=Row.Reach; PhaseOneAttackCooldown=Row.Cooldown; if (Row.AttackMontage) HeavyMontage=Row.AttackMontage;
}

bool AKapsBossEnemy::CanAttack() const
{
    return !IsDead() && !bAttackOnCooldown && !IsCommitted();
}

bool AKapsBossEnemy::TryRangedAttack(AActor* Target)
{
	if (!CanAttack() || !IsValid(Target) || !ProjectileClass)
	{
		return false;
	}

	const int32 ProjectileCount = bIsPhaseTwo ? PhaseTwoProjectileCount : 1;
	const float Spread = bIsPhaseTwo ? PhaseTwoSpreadDegrees : 0.0f;
	const FVector SpawnLocation = GetActorLocation() + FVector(0.0f, 0.0f, 70.0f);
	const FVector TargetLocation = Target->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
	const FVector BaseDirection = (TargetLocation - SpawnLocation).GetSafeNormal();

	for (int32 Index = 0; Index < ProjectileCount; ++Index)
	{
		const float Alpha = ProjectileCount == 1 ? 0.5f :
			static_cast<float>(Index) / static_cast<float>(ProjectileCount - 1);

		const float Angle = FMath::Lerp(-Spread * 0.5f, Spread * 0.5f, Alpha);
		const FVector Direction = BaseDirection.RotateAngleAxis(Angle, FVector::UpVector);

		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.Instigator = this;

		AKapsEnemyProjectile* Projectile = GetWorld()->SpawnActor<AKapsEnemyProjectile>(
			ProjectileClass,
			SpawnLocation + Direction * 100.0f,
			Direction.Rotation(),
			SpawnParameters
		);

		if (IsValid(Projectile))
		{
			Projectile->InitializeProjectile(
				ResolveAttackDamage(ProjectileDamage),
				ProjectileSpeed,
				GetController()
			);
		}
	}

	bAttackOnCooldown = true;

	GetWorldTimerManager().SetTimer(
		AttackCooldownTimer,
		this,
		&AKapsBossEnemy::ResetAttackCooldown,
		bIsPhaseTwo ? PhaseTwoAttackCooldown : PhaseOneAttackCooldown,
		false
	);

	return true;
}

bool AKapsBossEnemy::IsCommitted() const
{
    return bWindingUp || (GetWorld() && GetWorld()->GetTimeSeconds()<StunnedUntil);
}

bool AKapsBossEnemy::BeginHeavyAttack(APawn* Target)
{
    if (!CanAttack() || !IsValid(Target) || GetDistanceTo(Target)>HeavyReach) return false;
    HeavyTarget=Target; bWindingUp=true; Elapsed=0; Held=0; bPressStarted=false;
    if (HeavyMontage) PlayAnimMontage(HeavyMontage);
    else PlayProfileStrike();
    GetWorld()->GetSubsystem<UKapsDemoFlow>()->ShowChallenge(this,FText::FromString(TEXT("Зажми R · парирование")));
    return true;
}

void AKapsBossEnemy::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!bWindingUp) return;
    auto* Flow=GetWorld()->GetSubsystem<UKapsDemoFlow>();
    auto* Target=HeavyTarget.Get();
    auto* PC=Target ? Cast<APlayerController>(Target->GetController()) : nullptr;
    Elapsed+=Dt;
    if (PC && Flow->Screen==EKapsDemoScreen::Playing && !Flow->HasItemPanel())
    {
        if (PC->WasInputKeyJustPressed(EKeys::R)) bPressStarted=true;
        if (!PC->IsInputKeyDown(EKeys::R)) { bPressStarted=false; Held=0; }
        if (bPressStarted) Held+=Dt;
    }
    else { bPressStarted=false;Held=0; }
    const bool InReach=Target && GetDistanceTo(Target)<=HeavyReach && GetController() && GetController()->LineOfSightTo(Target);
    const bool Parried=InReach && Held>=FMath::Clamp(HoldSeconds,.05f,FMath::Max(.1f,Windup));
    if (!Parried && !IsDead() && PC && Elapsed<Windup && Flow->Screen==EKapsDemoScreen::Playing) return;
    bWindingUp=false;HeavyTarget.Reset();
    Flow->ShowChallenge(this,FText::GetEmpty());
    if (IsDead() || !PC || Flow->Screen!=EKapsDemoScreen::Playing) return;
    bAttackOnCooldown=true;
    GetWorldTimerManager().SetTimer(AttackCooldownTimer,this,&AKapsBossEnemy::ResetAttackCooldown,FMath::Max(.1f,PhaseOneAttackCooldown),false);
    if (Parried)
    {
        StunnedUntil=GetWorld()->GetTimeSeconds()+StunSeconds;
        if (HeavyMontage) StopAnimMontage(HeavyMontage);
        Flow->NotifyPickup(FText::FromString(TEXT("Удар отражён. Страж оглушён!")));
    }
    else if (InReach) UGameplayStatics::ApplyDamage(Target,ResolveAttackDamage(HeavyDamage),GetController(),this,nullptr);
}

void AKapsBossEnemy::EndPlay(const EEndPlayReason::Type Reason)
{
    if (bWindingUp && GetWorld())
        if (auto* Flow=GetWorld()->GetSubsystem<UKapsDemoFlow>()) Flow->ShowChallenge(this,FText::GetEmpty());
    Super::EndPlay(Reason);
}

void AKapsBossEnemy::EnterPhaseTwo()
{
	bIsPhaseTwo = true;
	GetCharacterMovement()->MaxWalkSpeed = PhaseTwoMoveSpeed;
}

void AKapsBossEnemy::ResetAttackCooldown()
{
	bAttackOnCooldown = false;
}
