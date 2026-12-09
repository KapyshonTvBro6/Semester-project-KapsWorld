#include "KapsWorld/AI/KapsRangedEnemy.h"
#include "KapsWorld/AI/KapsEnemyProjectile.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AKapsRangedEnemy::AKapsRangedEnemy()
{
	GetCharacterMovement()->MaxWalkSpeed = MovementSpeed;
	
	ProjectileClass = AKapsEnemyProjectile::StaticClass();
    BowGrip = CreateDefaultSubobject<USceneComponent>(TEXT("BowGrip"));
    BowGrip->SetupAttachment(GetMesh());
    BowOffset.SetRotation(FRotator(0.f, 0.f, 90.f).Quaternion());
}

void AKapsRangedEnemy::BeginPlay()
{
	Super::BeginPlay();

	GetCharacterMovement()->MaxWalkSpeed = MovementSpeed;
}

void AKapsRangedEnemy::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    if (!GetWorld() || !GetWorld()->IsGameWorld()) return;
    AttachBow();

    if (BowMesh)
    {
        auto* BowVisual = NewObject<UStaticMeshComponent>(this);
        BowVisual->SetupAttachment(BowGrip);
        BowVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        BowVisual->SetStaticMesh(BowMesh);
        BowVisual->RegisterComponent();
        return;
    }

    auto* Shaft = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (!Shaft) return;
    auto AddLimb = [this, Shaft](FVector Start, FVector End, float Radius)
    {
        auto* Limb = NewObject<UStaticMeshComponent>(this);
        Limb->SetupAttachment(BowGrip);
        Limb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Limb->SetStaticMesh(Shaft);
        Limb->SetRelativeLocationAndRotation((Start + End) * .5, (End - Start).ToOrientationQuat() * FQuat(FVector::YAxisVector, UE_HALF_PI));
        Limb->SetRelativeScale3D(FVector(Radius, Radius, (End - Start).Size() / 100));
        Limb->RegisterComponent();
    };
    for (int32 Sign : {-1, 1})
    {
        const FVector Mid(-7, 0, Sign * 25), Tip(-20, 0, Sign * 46);
        AddLimb(FVector::ZeroVector, Mid, .025f);
        AddLimb(Mid, Tip, .017f);
    }
    AddLimb(FVector(-20, 0, -46), FVector(-20, 0, 46), .004f);
}

void AKapsRangedEnemy::AttachBow()
{
    const FName Hand = GetMesh()->DoesSocketExist(BowHand) ? BowHand : NAME_None;
    BowGrip->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Hand);
    BowGrip->SetRelativeTransform(BowOffset);
    BowGrip->SetAbsolute(false, bKeepBowUpright, false);
    if (bKeepBowUpright) BowGrip->SetWorldRotation(GetActorQuat() * UprightBowRotation.Quaternion());
    if (Hand.IsNone()) BowGrip->AddWorldOffset(GetActorForwardVector() * 28.f + GetActorRightVector() * -26.f + FVector(0, 0, 37));
}

void AKapsRangedEnemy::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bKeepBowUpright) BowGrip->SetWorldRotation(GetActorQuat() * UprightBowRotation.Quaternion());
}

void AKapsRangedEnemy::ApplyProfile(const FKapsEnemyRow& Row)
{
    Super::ApplyProfile(Row);
    AttackDamage=Row.Damage; AttackRange=Row.Reach; FireCooldown=Row.Cooldown;
    AttachBow();
}

bool AKapsRangedEnemy::CanAttack() const
{
	return !IsDead() && !bAttackOnCooldown;
}

bool AKapsRangedEnemy::TryRangedAttack(AActor* Target)
{
	if (!CanAttack() || !IsValid(Target))
	{
		return false;
	}

	const float DistanceToTarget = FVector::Dist2D(
		GetActorLocation(),
		Target->GetActorLocation()
	);

	if (DistanceToTarget > AttackRange)
	{
		return false;
	}

	if (!IsValid(ProjectileClass))
	{
		return false;
	}

    const FVector TargetLocation = Target->GetActorLocation();
    const FVector Aim = (TargetLocation - GetActorLocation()).GetSafeNormal2D();
    if (Aim.IsNearlyZero()) return false;
    SetActorRotation(Aim.Rotation());
    const FVector SpawnLocation = GetActorLocation() + Aim * FMath::Min(75.f, DistanceToTarget * .5f) + FVector(0, 0, 18);

	const FVector ShotDirection =
		(TargetLocation - SpawnLocation).GetSafeNormal();

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.Instigator = this;

	AKapsEnemyProjectile* Projectile =
		GetWorld()->SpawnActor<AKapsEnemyProjectile>(
			ProjectileClass,
			SpawnLocation,
			ShotDirection.Rotation(),
			SpawnParameters
		);

	if (!IsValid(Projectile))
	{
		return false;
	}

    PlayProfileStrike();
	Projectile->UseArrowVisual();
	Projectile->InitializeProjectile(
		ResolveAttackDamage(AttackDamage),
		ProjectileSpeed,
		GetController()
	);

	bAttackOnCooldown = true;

	GetWorldTimerManager().SetTimer(
		AttackCooldownTimer,
		this,
		&AKapsRangedEnemy::ResetAttackCooldown,
		FireCooldown,
		false
	);

	return true;
}

void AKapsRangedEnemy::ResetAttackCooldown()
{
	bAttackOnCooldown = false;
}
