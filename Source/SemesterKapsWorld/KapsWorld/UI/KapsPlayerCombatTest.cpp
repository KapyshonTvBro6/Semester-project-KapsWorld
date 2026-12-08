#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ChildActorComponent.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Editor.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KapsWorld/AI/KapsEnemyBase.h"
#include "KapsWorld/Tavern/KapsNeedsSubsystem.h"
#include "KapsWorld/UI/KapsDemoFlow.h"
#include "KapsWorld/Weapons/KapsWeaponBase.h"
#include "Kismet/GameplayStatics.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

namespace
{
	const FName RangedTargetTag(TEXT("KapsAutomation.RangedTarget"));

	AKapsWeaponBase* Equip(ACharacter& Player, int32 Slot)
	{
		UFunction* Function = Player.FindFunction(TEXT("EquipWeaponSlot"));
		const FObjectPropertyBase* Active = FindFProperty<FObjectPropertyBase>(Player.GetClass(), TEXT("EquippedWeapon"));
		if (!Function || !Active)
		{
			return nullptr;
		}
		FStructOnScope Params(Function);
		for (TFieldIterator<FNumericProperty> It(Function); It; ++It)
		{
			if (It->HasAnyPropertyFlags(CPF_Parm) && !It->HasAnyPropertyFlags(CPF_OutParm) && It->IsInteger())
			{
				It->SetIntPropertyValue(It->ContainerPtrToValuePtr<void>(Params.GetStructMemory()), static_cast<int64>(Slot));
				Player.ProcessEvent(Function, Params.GetStructMemory());
				break;
			}
		}
		const UChildActorComponent* Mount = Cast<UChildActorComponent>(Active->GetObjectPropertyValue_InContainer(&Player));
		return Mount ? Cast<AKapsWeaponBase>(Mount->GetChildActor()) : nullptr;
	}

	bool HasAttackMessage(UWorld* World, const TCHAR* Prefix)
	{
		TArray<UUserWidget*> Overlays;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Overlays, UKapsDemoWidget::StaticClass());
		if (Overlays.Num() != 1)
		{
			return false;
		}
		TArray<UWidget*> Widgets;
		Overlays[0]->WidgetTree->GetAllWidgets(Widgets);
		for (const UWidget* Widget : Widgets)
		{
			const UTextBlock* Label = Cast<UTextBlock>(Widget);
			if (Label && Label->GetVisibility() == ESlateVisibility::HitTestInvisible &&
				Label->GetText().ToString().StartsWith(Prefix))
			{
				return true;
			}
		}
		return false;
	}

	AActor* CheckShot(UWorld& World, const ACharacter& Player, const AKapsWeaponBase& Weapon, FAutomationTestBase& Test)
	{
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			if (It->GetClass()->GetFName() == TEXT("BP_Arrow_C") && It->GetOwner() == &Player)
			{
				const FNumericProperty* Damage = FindFProperty<FNumericProperty>(Weapon.GetClass(), TEXT("Damage"));
				const FNumericProperty* ProjectileDamage = FindFProperty<FNumericProperty>(It->GetClass(), TEXT("ProjectileDamage"));
				const bool bMatchingDamage = Damage && ProjectileDamage &&
					Damage->GetFloatingPointPropertyValue(Damage->ContainerPtrToValuePtr<void>(&Weapon)) ==
					ProjectileDamage->GetFloatingPointPropertyValue(ProjectileDamage->ContainerPtrToValuePtr<void>(*It));
				Test.TestTrue(TEXT("Projectile receives the weapon damage value"), bMatchingDamage);
				return *It;
			}
		}
		Test.AddError(TEXT("An accepted shot did not spawn the equipped weapon's projectile."));
		return nullptr;
	}
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FStartKapsRunFromMenu, FAutomationTestBase*, Test);

bool FStartKapsRunFromMenu::Update()
{
	UWorld* World = GEditor->PlayWorld;
	UKapsDemoFlow* Flow = World ? World->GetSubsystem<UKapsDemoFlow>() : nullptr;
	if (!Flow || Flow->Screen != EKapsDemoScreen::Menu || !World->GetFirstPlayerController())
	{
		if (GetCurrentRunTime() < 30.0f)
		{
			return false;
		}
		Test->AddError(TEXT("Main menu did not become ready in PIE"));
		return true;
	}
	Flow->Play();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckKapsSwordAndSwap, FAutomationTestBase*, Test);

bool FCheckKapsSwordAndSwap::Update()
{
	UWorld* World = GEditor->PlayWorld;
	ACharacter* Player = World ? UGameplayStatics::GetPlayerCharacter(World, 0) : nullptr;
	if (!Player || !World->GetMapName().EndsWith(TEXT("KapsTaskRoute")))
	{
		if (GetCurrentRunTime() < 30.0f)
		{
			return false;
		}
		Test->AddError(TEXT("Player did not enter the dungeon from the main menu"));
		return true;
	}
	UKapsNeedsSubsystem* Needs = World->GetGameInstance()->GetSubsystem<UKapsNeedsSubsystem>();
	Test->TestEqual(TEXT("New run satiety survives travel from menu"), Needs->GetNeedsState().Satiety, 75.0f);
	Test->TestTrue(TEXT("New run sleepiness survives travel from menu"), Needs->GetNeedsState().Fatigue >= 20.0f);
	Needs->ResetNeeds();
	const auto* MountProperty = FindFProperty<FObjectPropertyBase>(Player->GetClass(), TEXT("EquippedWeapon"));
	const auto* Mount = MountProperty ? Cast<UChildActorComponent>(MountProperty->GetObjectPropertyValue_InContainer(Player)) : nullptr;
	AKapsWeaponBase* Sword = Mount ? Cast<AKapsWeaponBase>(Mount->GetChildActor()) : nullptr;
	if (!Test->TestNotNull(TEXT("Real sword in slot 1"), Sword))
	{
		return true;
	}
	FVector Forward = Player->GetActorForwardVector().GetSafeNormal2D();
    FHitResult Cursor;
    if (auto* PC = Cast<APlayerController>(Player->GetController()); PC && PC->GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility),false,Cursor))
    {
        const FVector Aim=(Cursor.ImpactPoint-Player->GetActorLocation()).GetSafeNormal2D();
        if (!Aim.IsNearlyZero()) Forward=Aim;
    }
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AKapsEnemyBase* Target = World->SpawnActor<AKapsEnemyBase>(
		Player->GetActorLocation() + 135.0f * Forward, FRotator::ZeroRotator, Spawn);
	AKapsEnemyBase* OutsideArc = World->SpawnActor<AKapsEnemyBase>(
		Player->GetActorLocation() - 135.0f * Forward, FRotator::ZeroRotator, Spawn);
	if (!Test->TestNotNull(TEXT("Melee target created"), Target) ||
		!Test->TestNotNull(TEXT("Miss target created"), OutsideArc))
	{
		return true;
	}
	Test->TestTrue(TEXT("Sword accepts attack"), Sword->TryPrimaryAttack());
	Test->TestTrue(TEXT("Starting sword plays an attack montage on the possessed character"), Player->GetCurrentMontage() != nullptr);
	Test->TestEqual(TEXT("One sword cost"), Needs->GetNeedsState().Satiety, 95.0f);
	TArray<UUserWidget*> Overlays;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Overlays, UKapsDemoWidget::StaticClass());
	if (Test->TestEqual(TEXT("One gameplay HUD"), Overlays.Num(), 1))
	{
		TArray<UWidget*> Widgets;
		Overlays[0]->WidgetTree->GetAllWidgets(Widgets);
		TArray<float> Values;
		for (UWidget* Widget : Widgets)
		{
			if (const UProgressBar* Bar = Cast<UProgressBar>(Widget))
			{
				Values.Add(Bar->GetPercent());
			}
		}
		Values.Sort();
		if (Test->TestEqual(TEXT("Exactly three HUD bars"), Values.Num(), 3))
		{
			const UKapsDemoFlow* Flow = World->GetSubsystem<UKapsDemoFlow>();
			Test->TestTrue(TEXT("Fatigue bar matches the needs state"),
				FMath::IsNearlyEqual(Values[0], Needs->GetNeedsState().Fatigue / 100.0f));
			Test->TestTrue(TEXT("Satiety bar reflects the accepted attack"), FMath::IsNearlyEqual(Values[1], 0.95f));
			Test->TestTrue(TEXT("HP bar matches player attributes"),
				FMath::IsNearlyEqual(Values[2], Flow->Health / Flow->MaxHealth));
		}
	}
	Test->TestFalse(TEXT("Spam during recovery is rejected"), Sword->TryPrimaryAttack());
	Test->TestEqual(TEXT("Spam keeps satiety"), Needs->GetNeedsState().Satiety, 95.0f);
	Test->TestTrue(TEXT("HUD explains the cooldown"), HasAttackMessage(World, TEXT("АТАКА НА ПЕРЕЗАРЯДКЕ · ")));
	Test->TestEqual(TEXT("Attack does not damage before contact"), Target->GetHealthPercent(), 1.0f);
	Sword->Tick(0.1f);
	Test->TestEqual(TEXT("Windup is harmless"), Target->GetHealthPercent(), 1.0f);
	Sword->Tick(0.21f);
	const float AfterHit = Target->GetHealthPercent();
	Test->TestTrue(TEXT("Blade makes contact with target"), AfterHit < 1.0f);
	Sword->Tick(0.22f);
	Test->TestEqual(TEXT("Same victim takes damage only once"), Target->GetHealthPercent(), AfterHit);
	Test->TestEqual(TEXT("An enemy outside the swing is missed"), OutsideArc->GetHealthPercent(), 1.0f);
	Target->Destroy();
	OutsideArc->Destroy();

	if (AKapsWeaponBase* Bow = Equip(*Player, 1))
	{
		Test->TestFalse(TEXT("Equipping bow cannot reset recovery"), Bow->TryPrimaryAttack());
		Test->TestEqual(TEXT("Blocked weapon swap preserves satiety"), Needs->GetNeedsState().Satiety, 95.0f);
	}
	else
	{
		Test->AddError(TEXT("Could not equip the real bow."));
	}
	UGameplayStatics::ApplyDamage(Player, 10.0f, nullptr, nullptr, nullptr);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckKapsBowCost, FAutomationTestBase*, Test);

bool FCheckKapsBowCost::Update()
{
	UWorld* World = GEditor->PlayWorld;
	ACharacter* Player = World ? UGameplayStatics::GetPlayerCharacter(World, 0) : nullptr;
	if (!Player)
	{
		return true;
	}
	UKapsNeedsSubsystem* Needs = World->GetGameInstance()->GetSubsystem<UKapsNeedsSubsystem>();
	Test->TestTrue(TEXT("Sleepiness increases during play"), Needs->GetNeedsState().Fatigue > 0.0f);
	Test->TestFalse(TEXT("Cooldown hint clears when ready"), HasAttackMessage(World, TEXT("АТАКА НА ПЕРЕЗАРЯДКЕ · ")));
	const UKapsDemoFlow* Flow = World->GetSubsystem<UKapsDemoFlow>();
	Test->TestTrue(TEXT("Player attributes reflect a nonlethal hit"), Flow->Health > 0.0f && Flow->Health < Flow->MaxHealth);
	if (AKapsWeaponBase* Bow = Equip(*Player, 1))
	{
		// Keep the normal projectile path clear of the test route's doors and scenery.
		Player->SetActorLocation(Player->GetActorLocation() + FVector(0.0, 0.0, 300.0),
			false, nullptr, ETeleportType::TeleportPhysics);
		Player->GetCharacterMovement()->DisableMovement();
		Needs->ResetNeeds();
		auto* Loot = World->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
        Test->TestFalse(TEXT("Unowned bow is blocked"), Bow->TryPrimaryAttack());
        Loot->GrantSilver(10);
        Test->TestTrue(TEXT("Smith can trade the bow"), Loot->TradeBow(true,10));
        Test->TestTrue(TEXT("Bow accepts a shot after recovery"), Bow->TryPrimaryAttack());
		Test->TestEqual(TEXT("Bow consumes its own cost"), Needs->GetNeedsState().Satiety, 97.0f);
		if (AActor* Shot = CheckShot(*World, *Player, *Bow, *Test))
		{
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AKapsEnemyBase* Target = World->SpawnActor<AKapsEnemyBase>(
				Shot->GetActorLocation() + 160.0f * Shot->GetActorForwardVector(), FRotator::ZeroRotator, Spawn);
			if (Test->TestNotNull(TEXT("Spawn target in the projectile path"), Target))
			{
				Target->Tags.Add(RangedTargetTag);
				Target->GetCharacterMovement()->DisableMovement();
			}
		}
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckKapsRangedCost, FAutomationTestBase*, Test);

bool FCheckKapsRangedCost::Update()
{
	UWorld* World = GEditor->PlayWorld;
	ACharacter* Player = World ? UGameplayStatics::GetPlayerCharacter(World, 0) : nullptr;
	if (!Player)
	{
		return true;
	}
	UKapsNeedsSubsystem* Needs = World->GetGameInstance()->GetSubsystem<UKapsNeedsSubsystem>();
	for (TActorIterator<AKapsEnemyBase> It(World); It; ++It)
	{
		if (It->ActorHasTag(RangedTargetTag))
		{
			Test->TestTrue(TEXT("The real projectile damaged its target"), It->GetHealthPercent() < 1.0f);
			It->Destroy();
			break;
		}
	}
	AKapsWeaponBase* SecondShot = Equip(*Player, 1);
	if (!Test->TestNotNull(TEXT("Real bow in slot 2"), SecondShot))
	{
		return true;
	}
	Needs->ChangeNeeds(-100.0f, 0.0f);
	Test->TestFalse(TEXT("Too little satiety blocks attack"), SecondShot->TryPrimaryAttack());
	Test->TestEqual(TEXT("Rejected attack leaves satiety"), Needs->GetNeedsState().Satiety, 0.0f);
	Test->TestTrue(TEXT("HUD explains insufficient satiety"), HasAttackMessage(World, TEXT("НЕДОСТАТОЧНО СЫТОСТИ")));
	Needs->ResetNeeds();
	Test->TestFalse(TEXT("Satiety hint clears when replenished"), HasAttackMessage(World, TEXT("НЕДОСТАТОЧНО СЫТОСТИ")));
	Test->TestTrue(TEXT("SecondShot fires once sufficiently fed"), SecondShot->TryPrimaryAttack());
	Test->TestEqual(TEXT("SecondShot consumes its own cost"), Needs->GetNeedsState().Satiety, 97.0f);
	CheckShot(*World, *Player, *SecondShot, *Test);
	UGameplayStatics::ApplyDamage(Player, 10000.0f, nullptr, nullptr, nullptr);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckKapsPlayerDeath, FAutomationTestBase*, Test);

bool FCheckKapsPlayerDeath::Update()
{
	const UWorld* World = GEditor->PlayWorld;
	const UKapsDemoFlow* Flow = World ? World->GetSubsystem<UKapsDemoFlow>() : nullptr;
	Test->TestTrue(TEXT("Lethal damage uses the existing player death flow"),
		Flow && Flow->Screen == EKapsDemoScreen::Death);
	return true;
}

// Automation delays use wall time; recovery and projectile flight use world time.
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FWaitKapsAttackRecovery, FAutomationTestBase*, Test);
bool FWaitKapsAttackRecovery::Update()
{
    UWorld* W = GEditor->PlayWorld;
    auto* P=W ? UGameplayStatics::GetPlayerCharacter(W,0) : nullptr;
    if (P)
    {
        for (TActorIterator<AKapsWeaponBase> It(W);It;++It)
            if (It->GetParentActor()==P && It->IsPrimaryAttackReady()) return true;
    }
    if (GetCurrentRunTime()>12.f) { Test->AddError(TEXT("Active weapon never became ready")); return true; }
    return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKapsPlayerCombatTest, "KapsWorld.Player.AttackRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKapsPlayerCombatTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::LoadMap(TEXT("/Game/Maps/KapsMainMenu"));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FStartKapsRunFromMenu(this));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckKapsSwordAndSwap(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitKapsAttackRecovery(this));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckKapsBowCost(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitKapsAttackRecovery(this));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckKapsRangedCost(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckKapsPlayerDeath(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
