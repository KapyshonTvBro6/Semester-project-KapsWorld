#include "KapsWorld/Weapons/KapsWeaponBase.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Character.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "KapsWorld/AI/KapsEnemyBase.h"
#include "KapsWorld/Tavern/KapsNeedsSubsystem.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "KapsWorld/UI/KapsDemoFlow.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	bool HasWeaponBlueprint(const UClass* Type, FName Name)
	{
		for (; Type; Type = Type->GetSuperClass())
		{
			if (Type->GetFName() == Name)
			{
				return true;
			}
		}
		return false;
	}
}

AKapsWeaponBase::AKapsWeaponBase()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
}

void AKapsWeaponBase::BeginPlay()
{
    Super::BeginPlay();
    if (!GetRootComponent()) return;
    auto* Character = Cast<ACharacter>(FindWielder());
    USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
    auto Pivot = [&](USceneComponent* Parent, FName Socket = NAME_None)
    {
        auto* Component = NewObject<USceneComponent>(this);
        Component->SetupAttachment(Parent, Socket);
        Component->RegisterComponent();
        return Component;
    };
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto Part = [&](USceneComponent* Parent,UStaticMesh* Mesh,FVector Offset,FRotator Rotation,FVector Scale)
    {
        auto* M = NewObject<UStaticMeshComponent>(this);
        M->SetupAttachment(Parent);
        M->SetStaticMesh(Mesh);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetCanEverAffectNavigation(false);
        M->SetRelativeLocationAndRotation(Offset,Rotation);
        M->SetRelativeScale3D(Scale);
        M->RegisterComponent();
        return M;
    };
    auto Bow = [&](USceneComponent* Parent)
    {
        auto Rod = [&](const FVector& A,const FVector& B,float Radius)
        {
            auto* Limb = Part(Parent,Cylinder,(A+B)*.5, FRotationMatrix::MakeFromZ(B-A).Rotator(),
                FVector(Radius/50,Radius/50,(B-A).Size()/100));
                if (Radius > 1.f) BowLimbs.Add(Limb);
        };
        for (int Sign : {-1,1})
        {
            FVector Mid(-8,0,Sign*32), Tip(-25,0,Sign*57);
            Rod(FVector::ZeroVector,Mid,2.4f);
            Rod(Mid,Tip,1.8f);
        }
        Rod(FVector(-25,0,-57),FVector(-25,0,57),.48f);
    };
    if (UsesMeleeSwing())
    {
        BladePivot = Pivot(GetRootComponent());
        TInlineComponentArray<UStaticMeshComponent*> Existing(this);
        for (auto* Mesh : Existing)
            if (Mesh->GetStaticMesh() && Mesh->IsVisible())
            {
                Mesh->AttachToComponent(BladePivot,FAttachmentTransformRules::KeepRelativeTransform);
                BladeSurface = Mesh;
                break;
            }
        if (!BladeSurface)
        {
            BladeSurface = Part(BladePivot,Cube,FVector(48,0,0),FRotator::ZeroRotator,FVector(.94,.095,.028));
            Part(BladePivot,Cube,FVector::ZeroVector,FRotator::ZeroRotator,FVector(.06,.27,.055));
            Part(BladePivot,Cube,FVector(-10,0,0),FRotator::ZeroRotator,FVector(.20,.065,.065));
        }
        OriginalBladeMaterial = BladeSurface->GetMaterial(0);
        AxePivot = Pivot(BladePivot);
        auto* AxeMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/KapsWorld/Art/Axe/mdvl_props_axe_01.mdvl_props_axe_01"));
        if (AxeMesh) Part(AxePivot,AxeMesh,FVector::ZeroVector,AxeGripRotation,FVector(.85));
        AxePivot->SetVisibility(false,true);
        if (Body)
        {
            BackBow = Pivot(Body,TEXT("spine_03"));
            BackBow->SetWorldLocationAndRotation(Character->GetActorTransform().TransformPosition(FVector(-24,0,32)),
                Character->GetActorRotation()+FRotator(0,0,32));
            Bow(BackBow);
        }
    }
    else if (HasWeaponBlueprint(GetClass(), TEXT("BP_Bow_C")))
    {
        auto* Grip = Body && Body->DoesSocketExist(TEXT("hand_l")) ? Pivot(Body,TEXT("hand_l")) : Pivot(GetRootComponent());
        if (Character) Grip->SetWorldRotation(Character->GetActorRotation());
        BowGrip = Grip;
        Bow(Grip);
        BowRestPosition = Grip->GetRelativeLocation();
        if (Body)
        {
            auto* Hip = Pivot(Body,TEXT("pelvis"));
            Hip->SetWorldLocationAndRotation(Character->GetActorTransform().TransformPosition(FVector(-15,-23,0)),
                Character->GetActorRotation()+FRotator(-65,180,0));
            Part(Hip,Cube,FVector(43,0,0),FRotator::ZeroRotator,FVector(.88,.105,.065));
            Part(Hip,Cube,FVector::ZeroVector,FRotator::ZeroRotator,FVector(.06,.27,.055));
            Part(Hip,Cube,FVector(-10,0,0),FRotator::ZeroRotator,FVector(.20,.065,.065));
        }
    }
    if (auto* Loot = UGameInstance::GetSubsystem<UKapsLootSubsystem>(GetGameInstance()))
    {
        Loot->OnLootChanged.AddUniqueDynamic(this,&AKapsWeaponBase::UpdateEquipmentAppearance);
        UpdateEquipmentAppearance();
    }
}

void AKapsWeaponBase::UpdateEquipmentAppearance()
{
    auto* Character = Cast<ACharacter>(FindWielder());
    auto* Loot = UGameInstance::GetSubsystem<UKapsLootSubsystem>(GetGameInstance());
    if (!Loot || !Character) return;
    if (BackBow) BackBow->SetVisibility(Loot->OwnsBow(),true);
    if (const auto* Row = Loot->FindSword(Loot->EquippedBow()))
        if (auto* BowMaterial = Row->Material.LoadSynchronous())
            for (UStaticMeshComponent* Limb : BowLimbs) if (Limb) Limb->SetMaterial(0,BowMaterial);
    if (!BladePivot || !BladeSurface) return;
    const bool bLeft = Loot->GetLootState().bUseLeftHand;
    const FName Socket = bLeft ? TEXT("hand_l") : TEXT("hand_r");
    if ((!bGripAttached || bLeft != bBladeInLeftHand) && Character->GetMesh()->DoesSocketExist(Socket))
    {
        BladePivot->AttachToComponent(Character->GetMesh(),FAttachmentTransformRules::SnapToTargetNotIncludingScale,Socket);
        BladePivot->SetWorldRotation(Character->GetActorRotation());
        bGripAttached = true;
        bBladeInLeftHand = bLeft;
    }
    const bool bAxe=Loot->GetActiveSword()==TEXT("WoodAxe");
    BladeSurface->SetVisibility(!bAxe);
    if (AxePivot) AxePivot->SetVisibility(bAxe,true);
    auto* Material = Loot->GetSwordMaterial();
    BladeSurface->SetMaterial(0,Material ? Material : OriginalBladeMaterial.Get());
}

FVector2D AKapsWeaponBase::GetContactWindow() const
{
    const float Start = FMath::Max(.01f,WindupSeconds);
    FVector2D Window(Start,Start+FMath::Max(.01f,ContactSeconds));
    if (AttackMontage)
    {
        for (const FAnimNotifyEvent& Notify : AttackMontage->Notifies)
        {
            if (Notify.NotifyStateClass && Notify.NotifyStateClass->GetNotifyName() == TEXT("KapsSwordContact"))
                Window = FVector2D(Notify.GetTriggerTime(),Notify.GetEndTriggerTime());
            if (Notify.NotifyName == TEXT("KapsContactBegin")) Window.X = Notify.GetTriggerTime();
            if (Notify.NotifyName == TEXT("KapsContactEnd")) Window.Y = Notify.GetTriggerTime();
        }
    }
    Window.X = FMath::Max(.01,Window.X);
    Window.Y = FMath::Max(Window.X+.01,Window.Y);
    return Window;
}

bool AKapsWeaponBase::TryPrimaryAttack()
{
	UWorld* World = GetWorld();
	if (!World || World->IsPaused())
	{
		return false;
	}

	APawn* Wielder = FindWielder();
	const bool bPlayerWeapon = Wielder && Wielder->IsPlayerControlled();
	UKapsAttackCooldown* Shared = bPlayerWeapon ? World->GetSubsystem<UKapsAttackCooldown>() : nullptr;
	UKapsDemoFlow* Flow = bPlayerWeapon ? World->GetSubsystem<UKapsDemoFlow>() : nullptr;
	const double Time = World->GetTimeSeconds();
	const double ReadyAt = Shared ? Shared->ReadyAt : LastAttackTime + GetAttackDelay();
	if (Flow && (Flow->Screen != EKapsDemoScreen::Playing || Flow->HasItemPanel() || Flow->Health <= 0.0f))
	{
		return false;
	}
	if (Time < ReadyAt)
	{
		if (Flow)
		{
			Flow->ShowAttackCooldown(static_cast<float>(ReadyAt - Time));
		}
		return false;
	}
	if ((Shared && Shared->bAcceptingAttack) || (UsesMeleeSwing() && !Wielder) || !CanPerformPrimaryAttack())
	{
		return false;
	}

    auto* Loot = bPlayerWeapon ? UGameInstance::GetSubsystem<UKapsLootSubsystem>(World->GetGameInstance()) : nullptr;
    if (Loot && HasWeaponBlueprint(GetClass(), TEXT("BP_Bow_C")) && !Loot->OwnsBow())
    {
        if (Flow) Flow->NotifyPickup(FText::FromString(TEXT("Лук можно купить у кузнеца или найти в сундуке")));
        return false;
    }
	if (Shared)
	{
		TGuardValue<bool> Accepting(Shared->bAcceptingAttack, true);
		UKapsNeedsSubsystem* Needs = UGameInstance::GetSubsystem<UKapsNeedsSubsystem>(World->GetGameInstance());
        const float BaseCost = GetSatietyCost() * (Loot ? Loot->GetAttackCostMultiplier() : 1.f);
        const float Cost = Needs ? Needs->AttackCostAtCurrentFatigue(BaseCost) : BaseCost;
		if (!Needs || !Needs->TrySpendAttackSatiety(Cost))
		{
			if (Flow)
			{
				Flow->ShowAttackNeeds(Cost);
			}
			return false;
		}
		Shared->ReadyAt = Time + GetAttackDelay();
	}
	LastAttackTime = Time;
    if (AttackMontage)
        if (ACharacter* Character = Cast<ACharacter>(Wielder))
            Character->PlayAnimMontage(AttackMontage);
	if (Flow)
	{
		Flow->ClearAttackFeedback();
	}
	if (UsesMeleeSwing())
	{
		StartSwing(Wielder);
	}
	else
	{
		TGuardValue<float> TrainedDamage(Damage, Damage + (Loot ? Loot->GetDamageBonus(false) : 0.0f));
        if (BowGrip)
        {
            BowGrip->SetRelativeLocation(BowRestPosition + FVector(-12,0,4));
            GetWorldTimerManager().SetTimer(BowRecoilTimer,this,&AKapsWeaponBase::ResetBowPose,.12f);
        }
		PerformPrimaryAttack();
	}

	return true;
}

void AKapsWeaponBase::ResetBowPose()
{
    if (BowGrip) BowGrip->SetRelativeLocation(BowRestPosition);
}

bool AKapsWeaponBase::IsPrimaryAttackReady() const
{
	const UWorld* World = GetWorld();

	if (!World)
	{
		return false;
	}

	const APawn* Wielder = FindWielder();
	const UKapsAttackCooldown* Shared = Wielder && Wielder->IsPlayerControlled()
		? World->GetSubsystem<UKapsAttackCooldown>() : nullptr;
	return World->GetTimeSeconds() >= (Shared ? Shared->ReadyAt : LastAttackTime + GetAttackDelay());
}

bool AKapsWeaponBase::CanPerformPrimaryAttack_Implementation() const
{
	return true;
}

APawn* AKapsWeaponBase::FindWielder() const
{
	if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		return OwnerPawn;
	}
	if (APawn* ParentPawn = Cast<APawn>(GetParentActor()))
	{
		return ParentPawn;
	}
	if (APawn* AttachedPawn = Cast<APawn>(GetAttachParentActor()))
	{
		return AttachedPawn;
	}
	return GetInstigator();
}

bool AKapsWeaponBase::UsesMeleeSwing() const
{
	return bUseMeleeSwing || HasWeaponBlueprint(GetClass(), TEXT("BP_Sword_C"));
}

float AKapsWeaponBase::GetSatietyCost() const
{
	if (AttackSatietyCost >= 0.0f)
	{
		return AttackSatietyCost;
	}
	if (UsesMeleeSwing())
	{
		return 5.0f;
	}
	return HasWeaponBlueprint(GetClass(), TEXT("BP_AutoGun_C")) ? 1.5f : 3.0f;
}

float AKapsWeaponBase::GetAttackDelay() const
{
	const float Delay = FMath::Max(0.01f, AttackCooldown);
	return UsesMeleeSwing()
		? FMath::Max(Delay, static_cast<float>(GetContactWindow().Y) + FMath::Max(0.01f, RecoverySeconds))
		: Delay;
}

void AKapsWeaponBase::StartSwing(APawn* Wielder)
{
	SwingElapsed = 0.0f;
    SwingForward = Wielder->GetActorForwardVector().GetSafeNormal2D();
    if (APlayerController* PC = Cast<APlayerController>(Wielder->GetController()))
    {
        FHitResult Cursor;
        if (PC->GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility),false,Cursor))
        {
            const FVector Aim = (Cursor.ImpactPoint-Wielder->GetActorLocation()).GetSafeNormal2D();
            if (!Aim.IsNearlyZero())
            {
                SwingForward = Aim;
                Wielder->SetActorRotation(Aim.Rotation());
            }
        }
    }
	SwingWielder = Wielder;
	SwingHits.Reset();
	if (USceneComponent* Root = BladePivot ? BladePivot.Get() : GetRootComponent())
	{
		RestRotation = Root->GetRelativeRotation().Quaternion();
	}
	SetActorTickEnabled(true);
}

void AKapsWeaponBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APawn* Wielder = SwingWielder.Get();
	const UKapsDemoFlow* Flow = GetWorld()->GetSubsystem<UKapsDemoFlow>();
	if (!Wielder || (Wielder->IsPlayerControlled() && Flow &&
			(Flow->Screen != EKapsDemoScreen::Playing || Flow->Health <= 0.0f)))
	{
		EndSwing();
		return;
	}

	const FVector2D Window = GetContactWindow();
	const float Windup = Window.X;
	const float Contact = Window.Y - Window.X;
	const float Recovery = FMath::Max(0.01f, RecoverySeconds);
	const float HalfAngle = FMath::Clamp(SwingHalfAngle, 5.0f, 85.0f);
	const float PreviousTime = SwingElapsed;
	SwingElapsed += DeltaSeconds;
	const auto ContactAngle = [Windup, Contact, HalfAngle](float Time)
	{
		return FMath::Lerp(-HalfAngle, HalfAngle, FMath::Clamp((Time - Windup) / Contact, 0.0f, 1.0f));
	};
	if (SwingElapsed >= Windup && PreviousTime < Windup + Contact)
	{
		TraceSwing(*Wielder, ContactAngle(PreviousTime), ContactAngle(SwingElapsed));
	}

	if (SwingElapsed >= Windup + Contact + Recovery)
	{
		EndSwing();
		return;
	}
	float Angle = ContactAngle(SwingElapsed);
	if (SwingElapsed < Windup)
	{
		Angle = -HalfAngle * (SwingElapsed / Windup);
	}
	else if (SwingElapsed > Windup + Contact)
	{
		Angle = HalfAngle * (1.0f - (SwingElapsed - Windup - Contact) / Recovery);
	}
	const auto* Character=Cast<ACharacter>(Wielder);
    if (AttackMontage && Character && Character->GetCurrentMontage()==AttackMontage) return;
	if (USceneComponent* Root = BladePivot ? BladePivot.Get() : GetRootComponent())
	{
		Root->SetRelativeRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(Angle)) * RestRotation);
	}
}

void AKapsWeaponBase::TraceSwing(APawn& Wielder, float PreviousAngle, float CurrentAngle)
{
	UWorld* World = GetWorld();
	const FVector Center = Wielder.GetActorLocation();
	const FVector Forward = SwingForward;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(KapsSwordContact), false, &Wielder);
	Query.AddIgnoredActor(this);
	const FCollisionObjectQueryParams Pawns(ECC_Pawn);
	// The room and interaction volumes overlap Pawns. Only a blocking surface occludes a strike.
	const FCollisionShape Blade = FCollisionShape::MakeSphere(FMath::Max(1.0f, SwingThickness));
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(FMath::Abs(CurrentAngle - PreviousAngle) / 5.0f));
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		const float Angle = FMath::Lerp(PreviousAngle, CurrentAngle, static_cast<float>(Step) / Steps);
		const FVector Direction = Forward.RotateAngleAxis(Angle, FVector::UpVector);
		TArray<FHitResult> Hits;
		World->SweepMultiByObjectType(Hits, Center,
			Center + Direction * FMath::Max(50.0f, SwingReach), FQuat::Identity, Pawns, Blade, Query);
		for (const FHitResult& Hit : Hits)
		{
			AKapsEnemyBase* Enemy = Cast<AKapsEnemyBase>(Hit.GetActor());
			if (!IsValid(Enemy) || Enemy->IsDead() || SwingHits.Contains(Enemy))
			{
				continue;
			}
			FHitResult Block;
			if (World->LineTraceSingleByChannel(Block, Center, Enemy->GetActorLocation(), ECC_Visibility, Query)
				&& Block.GetActor() != Enemy)
			{
				continue;
			}
			SwingHits.Add(Enemy);
			const auto* Loot = Wielder.IsPlayerControlled() ? UGameInstance::GetSubsystem<UKapsLootSubsystem>(GetGameInstance()) : nullptr;
			const float Applied = UGameplayStatics::ApplyDamage(Enemy, Damage + (Loot ? Loot->GetDamageBonus(true) : 0.0f), Wielder.GetController(), this, nullptr);
			if (Applied > 0 && Wielder.IsPlayerControlled())
				if (auto* HUD = World->GetSubsystem<UKapsDemoFlow>()) HUD->ShowHit(Applied);
		}
	}
}

void AKapsWeaponBase::EndSwing()
{
	if (USceneComponent* Root = BladePivot ? BladePivot.Get() : GetRootComponent())
	{
		Root->SetRelativeRotation(RestRotation);
	}
	SwingHits.Reset();
	SwingWielder.Reset();
	SetActorTickEnabled(false);
}
