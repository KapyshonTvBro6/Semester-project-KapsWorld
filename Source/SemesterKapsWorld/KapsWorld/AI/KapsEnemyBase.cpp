// KapsEnemyBase.cpp
#include "KapsWorld/AI/KapsEnemyBase.h"

#include "AIController.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/WidgetComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "KapsWorld/AI/KapsResourcePickup.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "KapsWorld/Quests/KapsSideQuestSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Blueprint/UserWidget.h"
#include "Components/ProgressBar.h"

AKapsEnemyBase::AKapsEnemyBase()
{
	PrimaryActorTick.bCanEverTick = true;

	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	HealthText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("HealthText"));
	HealthText->SetupAttachment(GetRootComponent());
	HealthText->SetHorizontalAlignment(EHTA_Center);
	HealthText->SetVerticalAlignment(EVRTA_TextCenter);
	HealthText->SetWorldSize(30.0f);
	HealthText->SetTextRenderColor(FColor::Green);
	HealthText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HealthText->SetCastShadow(false);

	HealthBar = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthBar"));
	HealthBar->SetupAttachment(HealthText);
	HealthBar->SetRelativeLocation(FVector(0, 0, -22));
	HealthBar->SetDrawSize(FVector2D(72, 8));
	HealthBar->SetTwoSided(true);
	HealthBar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HealthBar->SetGenerateOverlapEvents(false);
	HealthBar->SetCanEverAffectNavigation(false);
	HealthBar->SetManuallyRedraw(true);
	HealthBar->SetTickMode(ETickMode::Disabled);
}

void AKapsEnemyBase::BeginPlay()
{
	Super::BeginPlay();

	CurrentHealth = MaxHealth;
	HealthText->SetRelativeLocation(FVector(0.0f, 0.0f,
		GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 35.0f));
	if (FSlateApplication::IsInitialized() && !IsRunningDedicatedServer())
	{
		HealthBar->SetWidgetClass(LoadClass<UUserWidget>(nullptr,TEXT("/Game/KapsWorld/UI/WBP_EnemyHealth.WBP_EnemyHealth_C")));
        HealthBar->InitWidget();
        if (auto* Widget = HealthBar->GetUserWidgetObject())
            HealthBarWidget = Cast<UProgressBar>(Widget->GetWidgetFromName(TEXT("EnemyFill")));
	}
	UpdateHealthDisplay();
	FaceHealthDisplayToCamera();
}

void AKapsEnemyBase::ApplyProfile(const FKapsEnemyRow& Row)
{
    QuestTarget = Row.QuestTarget;
    auto* Body = Row.Body.LoadSynchronous();
    if (Body)
    {
        GetMesh()->SetSkeletalMeshAsset(Body);
        GetMesh()->SetRelativeTransform(Row.MeshTransform);
        GetMesh()->SetVisibility(true);
        for (const auto& Entry: Row.BodyParts)
        {
            auto* PartMesh=Entry.LoadSynchronous();
            if (!PartMesh || PartMesh==Body) continue;
            auto* Part=NewObject<USkeletalMeshComponent>(this);
            Part->SetupAttachment(GetMesh());
            Part->SetSkeletalMeshAsset(PartMesh);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetLeaderPoseComponent(GetMesh());
            Part->RegisterComponent();
        }
        IdleClip=Row.Idle.LoadSynchronous(); WalkClip=Row.Walk.LoadSynchronous(); StrikeClip=Row.Strike.LoadSynchronous();
        if (IdleClip && !Row.AnimationBlueprint) GetMesh()->PlayAnimation(IdleClip,true);
    }
    else if (auto* BodyMesh=Row.StaticBody.LoadSynchronous())
    {
        GetMesh()->SetVisibility(false,true);
        StaticBody=NewObject<UStaticMeshComponent>(this);
        StaticBody->SetupAttachment(GetRootComponent());
        StaticBody->SetStaticMesh(BodyMesh);
        StaticBody->SetRelativeTransform(Row.MeshTransform);
        StaticBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        StaticBody->RegisterComponent();
    }
    if (Body || StaticBody)
    {
        TInlineComponentArray<UStaticMeshComponent*> Components(this);
        for (auto* Component : Components)
        {
            const UStaticMesh* MeshAsset = Component->GetStaticMesh();
            if (MeshAsset && MeshAsset->GetFName() == TEXT("robot_unity_test"))
            {
                Component->SetVisibility(false);
                Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            }
        }
    }
    if (Row.AnimationBlueprint) GetMesh()->SetAnimInstanceClass(Row.AnimationBlueprint);
    if (Row.AttackMontage) StrikeMontage=Row.AttackMontage;
    MaxHealth=FMath::Max(1.f,Row.Health);
    GetCharacterMovement()->MaxWalkSpeed=FMath::Max(1.f,Row.MoveSpeed);
}

void AKapsEnemyBase::ScaleSpawnHealth(float Multiplier)
{
    MaxHealth *= FMath::Clamp(Multiplier, .1f, 10.f);
    CurrentHealth = MaxHealth;
    UpdateHealthDisplay();
}

void AKapsEnemyBase::OverrideSpawnHealth(float Value)
{
    MaxHealth = FMath::Max(1.f, Value);
    CurrentHealth = MaxHealth;
    UpdateHealthDisplay();
}

void AKapsEnemyBase::OverrideSpawnLoot(int32 MinSilver, int32 MaxSilver, FName WeaponId, float WeaponChance)
{
    const FName SilverId(TEXT("Silver"));
    ResourceDrops.RemoveAll([SilverId](const FKapsResourceDrop& Drop)
    {
        return Drop.ResourceId == SilverId || Drop.ResourceId.ToString().StartsWith(TEXT("Weapon."));
    });
    DefaultSilverDrop = 0;
    FKapsResourceDrop& Silver = ResourceDrops.AddDefaulted_GetRef();
    Silver.ResourceId = SilverId;
    Silver.MinAmount = FMath::Max(0, MinSilver);
    Silver.MaxAmount = FMath::Max(Silver.MinAmount, MaxSilver);

    const UKapsLootSubsystem* Loot = UGameInstance::GetSubsystem<UKapsLootSubsystem>(GetGameInstance());
    if (Loot && Loot->FindSword(WeaponId) && WeaponChance > 0.f)
    {
        FKapsResourceDrop& Weapon = ResourceDrops.AddDefaulted_GetRef();
        Weapon.ResourceId = FName(*(TEXT("Weapon.") + WeaponId.ToString()));
        Weapon.DropChance = FMath::Clamp(WeaponChance, 0.f, 100.f);
        Weapon.MinAmount = Weapon.MaxAmount = 1;
    }
}

void AKapsEnemyBase::PlayProfileStrike()
{
    if (StrikeMontage && GetMesh()->GetAnimInstance()) PlayAnimMontage(StrikeMontage);
    else if (StrikeClip)
    {
        GetMesh()->PlayAnimation(StrikeClip,false);
        StrikeEndsAt=GetWorld()->GetTimeSeconds()+StrikeClip->GetPlayLength();
    }
}

void AKapsEnemyBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bIsDead)
	{
        if (IdleClip && WalkClip && GetMesh()->GetAnimationMode()==EAnimationMode::AnimationSingleNode && GetWorld()->GetTimeSeconds()>=StrikeEndsAt)
        {
            const bool Moving=GetVelocity().SizeSquared2D()>100.f;
            if (Moving!=bWalkingPose || StrikeEndsAt>0)
            {
                bWalkingPose=Moving;
                StrikeEndsAt=0;
                GetMesh()->PlayAnimation(Moving ? WalkClip : IdleClip,true);
            }
        }
        FaceHealthDisplayToCamera();
		return;
	}

	DeathElapsed += DeltaSeconds;
	const float Alpha = FMath::Clamp(DeathElapsed / FMath::Max(DeathSinkDuration, 0.1f), 0.0f, 1.0f);
	SetActorLocation(DeathStartLocation - FVector(0.0f, 0.0f,
		FMath::Max(DeathSinkDepth, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 2.0f) * Alpha));
	if (Alpha >= 1.0f)
	{
		Destroy();
	}
}

void AKapsEnemyBase::FaceHealthDisplayToCamera()
{
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const FRotationMatrix CameraAxes(Camera->GetCameraRotation());
		HealthText->SetWorldRotation(FRotationMatrix::MakeFromXZ(
			-CameraAxes.GetUnitAxis(EAxis::X), CameraAxes.GetUnitAxis(EAxis::Z)).Rotator());
	}
}

void AKapsEnemyBase::UpdateHealthDisplay()
{
	HealthText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"),
		FMath::CeilToInt(CurrentHealth), FMath::CeilToInt(MaxHealth))));
	const float HealthPercent = GetHealthPercent();
	const FLinearColor HealthColor = FMath::Lerp(FLinearColor::Red, FLinearColor::Green, HealthPercent);
	HealthText->SetTextRenderColor(HealthColor.ToFColor(true));
	if (IsValid(HealthBarWidget))
	{
		HealthBarWidget->SetPercent(HealthPercent);

		HealthBar->RequestRenderUpdate();
	}
}

float AKapsEnemyBase::TakeDamage(
	float DamageAmount,
	FDamageEvent const& DamageEvent,
	AController* EventInstigator,
	AActor* DamageCauser
)
{
	if (bIsDead || DamageAmount <= 0.0f)
	{
		return 0.0f;
	}

	const float AppliedDamage = Super::TakeDamage(
		DamageAmount,
		DamageEvent,
		EventInstigator,
		DamageCauser
	);

	if (AppliedDamage <= 0.0f)
	{
		return 0.0f;
	}

	const float PreviousHealth = CurrentHealth;

	CurrentHealth = FMath::Clamp(
		CurrentHealth - AppliedDamage,
		0.0f,
		MaxHealth
	);

	UpdateHealthDisplay();
	OnHealthChanged.Broadcast(
		CurrentHealth,
		CurrentHealth - PreviousHealth
	);

	if (CurrentHealth <= 0.0f)
	{
		if (EventInstigator && EventInstigator->IsPlayerController() && !QuestTarget.IsNone())
            if (auto* Quests = GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>())
                Quests->RecordDefeatObjective(QuestTarget);
		Die();
	}

	return AppliedDamage;
}

bool AKapsEnemyBase::IsDead() const
{
	return bIsDead;
}

float AKapsEnemyBase::GetHealthPercent() const
{
	return MaxHealth > 0.0f ? CurrentHealth / MaxHealth : 0.0f;
}

void AKapsEnemyBase::Die()
{
	if (bIsDead)
	{
		return;
	}

	bIsDead = true;
	DeathStartLocation = GetActorLocation();
	DeathElapsed = 0.0f;
	HealthText->SetVisibility(false);
	HealthBar->SetVisibility(false);
	// Cancel pending attacks, including the dash windup/end callbacks in subclasses.
	GetWorldTimerManager().ClearAllTimersForObject(this);

	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->StopMovement();
	}
	DetachFromControllerPendingDestroy();

	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	SetActorTickEnabled(true);
	// Fallback cleanup if a Blueprint later disables Tick during its death event.
	SetLifeSpan(FMath::Max(DeathSinkDuration, 0.1f) + 0.5f);

	SpawnResourceDrops();

	OnEnemyDied.Broadcast(this);
}

void AKapsEnemyBase::SpawnResourceDrops()
{
	static const FName SilverId(TEXT("Silver"));
	bool bHasSilverEntry = false;
	for (const FKapsResourceDrop& Drop : ResourceDrops)
	{
		bHasSilverEntry |= Drop.ResourceId == SilverId;
		SpawnResourceDrop(Drop);
	}

	if (!bHasSilverEntry && DefaultSilverDrop > 0)
	{
		FKapsResourceDrop SilverDrop;
		SilverDrop.ResourceId = SilverId;
		SilverDrop.MinAmount = DefaultSilverDrop;
		SilverDrop.MaxAmount = DefaultSilverDrop;
		SpawnResourceDrop(SilverDrop);
	}
}

void AKapsEnemyBase::SpawnResourceDrop(const FKapsResourceDrop& Drop)
{
	if (Drop.ResourceId.IsNone() || Drop.DropChance <= 0.0f ||
		(Drop.DropChance < 100.0f && FMath::FRandRange(0.0f, 100.0f) >= Drop.DropChance))
	{
		return;
	}

	const int32 MaxAmount = FMath::Max(Drop.MinAmount, Drop.MaxAmount);
	const int32 Amount = FMath::RandRange(Drop.MinAmount, MaxAmount);
    if (Amount <= 0) return;
	const FVector Offset = FMath::VRand() * LootScatterRadius;
	const FVector SpawnLocation = GetActorLocation() + FVector(Offset.X, Offset.Y, 20.0f);
	const FTransform SpawnTransform(FRotator::ZeroRotator, SpawnLocation);
	TSubclassOf<AKapsResourcePickup> PickupClass = Drop.PickupClass;
	if (!PickupClass)
	{
		PickupClass = AKapsResourcePickup::StaticClass();
	}

	AKapsResourcePickup* Pickup = GetWorld()->SpawnActorDeferred<AKapsResourcePickup>(PickupClass, SpawnTransform);
	if (IsValid(Pickup))
	{
		Pickup->InitializePickup(Drop.ResourceId, Amount);
		Pickup->FinishSpawning(SpawnTransform);
		if (IsValid(Pickup)) Pickup->TryCollect(UGameplayStatics::GetPlayerPawn(this, 0));
	}
}
