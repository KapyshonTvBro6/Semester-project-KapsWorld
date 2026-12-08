#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "KapsWorld/AI/KapsBossEnemy.h"
#include "KapsWorld/AI/KapsMeleeEnemy.h"
#include "KapsWorld/AI/KapsRangedEnemy.h"
#include "KapsWorld/Dungeon/KapsCombatDoor.h"
#include "KapsWorld/Dungeon/KapsCombatRoom.h"
#include "KapsWorld/Dungeon/KapsDungeonDaySubsystem.h"
#include "KapsWorld/Dungeon/KapsDungeonEnemySpawn.h"
#include "KapsWorld/Dungeon/KapsDungeonKeyGate.h"
#include "KapsWorld/Dungeon/KapsDungeonKeySubsystem.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "KapsWorld/Save/KapsCheckpointSave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "UObject/UnrealType.h"

#if WITH_EDITOR
#include "Editor.h"
#include "EngineUtils.h"
#include "KapsWorld/Save/KapsCheckpointSubsystem.h"
#include "KapsWorld/Tavern/KapsTavernStation.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKapsDungeonDayTest, "KapsWorld.Dungeon.EncounterAndNextDay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKapsDungeonDayTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	GameInstance->InitializeStandalone();
	UWorld* World = GameInstance->GetWorld();
	ON_SCOPE_EXIT
	{
		World->BeginTearingDown();
		GameInstance->Shutdown();
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};

	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->BeginPlay();

	UKapsDungeonDaySubsystem* Day = GameInstance->GetSubsystem<UKapsDungeonDaySubsystem>();
	UKapsLootSubsystem* Loot = GameInstance->GetSubsystem<UKapsLootSubsystem>();
	if (!TestNotNull(TEXT("Dungeon day subsystem"), Day) || !TestNotNull(TEXT("Loot subsystem"), Loot))
	{
		return false;
	}

	const auto MakeSpawn = [World](FName Id, TSubclassOf<AKapsEnemyBase> EnemyClass, FVector Location)
	{
		const FTransform Transform(Location);
		AKapsDungeonEnemySpawn* SpawnPoint = World->SpawnActorDeferred<AKapsDungeonEnemySpawn>(
			AKapsDungeonEnemySpawn::StaticClass(), Transform);
		SpawnPoint->SpawnId = Id;
		SpawnPoint->EnemyClass = EnemyClass;
		SpawnPoint->FinishSpawning(Transform);
		return SpawnPoint;
	};

	const FName MeleeId(TEXT("Test.SectorA.Melee"));
	const FName RangedId(TEXT("Test.SectorA.Ranged"));
	const FName BossId(TEXT("Test.SectorB.Boss"));
	const FVector MeleeLocation(200.0, 0.0, 200.0);
	const FVector RangedLocation(450.0, 0.0, 200.0);
	AKapsDungeonEnemySpawn* Melee = MakeSpawn(MeleeId, AKapsMeleeEnemy::StaticClass(), MeleeLocation);
	AKapsDungeonEnemySpawn* Ranged = MakeSpawn(RangedId, AKapsRangedEnemy::StaticClass(), RangedLocation);
	AKapsDungeonEnemySpawn* Boss = MakeSpawn(BossId, AKapsBossEnemy::StaticClass(), FVector(750.0, 0.0, 200.0));
	if (!TestNotNull(TEXT("Melee enemy spawned"), Melee->GetActiveEnemy()) ||
		!TestNotNull(TEXT("Ranged enemy spawned"), Ranged->GetActiveEnemy()) ||
		!TestNotNull(TEXT("Boss spawned"), Boss->GetActiveEnemy()))
	{
		return false;
	}

	AKapsCombatDoor* Door = World->SpawnActor<AKapsCombatDoor>();
	UBoxComponent* Barrier = Door->FindComponentByClass<UBoxComponent>();
	AKapsCombatRoom* EmptyRoom = World->SpawnActor<AKapsCombatRoom>();
	TestFalse(TEXT("Empty encounter stays open"), EmptyRoom->TryStartEncounter());
	AKapsCombatRoom* Room = World->SpawnActorDeferred<AKapsCombatRoom>(
		AKapsCombatRoom::StaticClass(), FTransform::Identity);
	const FArrayProperty* SpawnList = FindFProperty<FArrayProperty>(AKapsCombatRoom::StaticClass(), TEXT("EnemySpawns"));
	const FArrayProperty* DoorList = FindFProperty<FArrayProperty>(AKapsCombatRoom::StaticClass(), TEXT("Doors"));
	if (!TestNotNull(TEXT("Room spawn list property"), SpawnList) || !TestNotNull(TEXT("Room door list property"), DoorList))
	{
		return false;
	}
	*SpawnList->ContainerPtrToValuePtr<TArray<TObjectPtr<AKapsDungeonEnemySpawn>>>(Room) = {Melee, Ranged};
	*DoorList->ContainerPtrToValuePtr<TArray<TObjectPtr<AKapsCombatDoor>>>(Room) = {Door};
	Room->FinishSpawning(FTransform::Identity);

	TestFalse(TEXT("Door starts open"), Door->IsCombatLocked());
	TestTrue(TEXT("Entering a populated room activates combat"), Room->TryStartEncounter());
	TestTrue(TEXT("Encounter locks its linked door"), Door->IsCombatLocked());
	TestTrue(TEXT("Door has collision while locked"), Barrier->GetCollisionEnabled() != ECollisionEnabled::NoCollision);

	Melee->GetActiveEnemy()->TakeDamage(10000.0f, FDamageEvent(), nullptr, nullptr);
	TestTrue(TEXT("One living enemy keeps the room locked"), Door->IsCombatLocked());
	Boss->GetActiveEnemy()->TakeDamage(10000.0f, FDamageEvent(), nullptr, nullptr);
	TestTrue(TEXT("A kill outside this room does not unlock it"), Door->IsCombatLocked());
	Ranged->GetActiveEnemy()->TakeDamage(10000.0f, FDamageEvent(), nullptr, nullptr);
	TestFalse(TEXT("The final linked enemy opens the door"), Door->IsCombatLocked());
	TestTrue(TEXT("Open door has no collision"), Barrier->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	TestFalse(TEXT("Re-entering the cleared room does not close it"), Room->TryStartEncounter());

	Melee->Destroy();
	AKapsDungeonEnemySpawn* Revisited = MakeSpawn(MeleeId, AKapsMeleeEnemy::StaticClass(), MeleeLocation);
	TestFalse(TEXT("Recreating a spawn point today does not revive its enemy"), Revisited->IsAliveForEncounter());
	TestTrue(TEXT("Boss defeat inferred from class"), Day->IsEnemyDefeated(BossId, true));

	const FName ChestId(TEXT("Test.SectorA.Chest"));
	TestTrue(TEXT("Claim chest before sleep"), Loot->TryClaimChest(ChestId, 10, NAME_None));
	const FKapsDungeonDayState Next = Day->MakeNextDayState();
	TestEqual(TEXT("Preview does not change current day"), Day->GetDay(), 1);
	TestTrue(TEXT("Preview clears only regular enemies"), Next.DefeatedEnemies.IsEmpty() && Next.DefeatedBosses.Contains(BossId));
	TestTrue(TEXT("Sleep advances the day"), Day->AdvanceDay());
	TestEqual(TEXT("New day applied"), Day->GetDay(), 2);
	TestTrue(TEXT("Regular spawns are alive after sleep"), Revisited->IsAliveForEncounter() && Ranged->IsAliveForEncounter());
	TestFalse(TEXT("Boss does not respawn"), Boss->IsAliveForEncounter());
	TestFalse(TEXT("Entering again is required to lock the room"), Door->IsCombatLocked());
	TestTrue(TEXT("Repopulated encounter can be started again"), Room->TryStartEncounter());
	TestTrue(TEXT("Claimed chest survives the next day"), Loot->IsChestOpened(ChestId));

	Day->ResetDungeonDay();
	TestEqual(TEXT("New run resets the day"), Day->GetDay(), 1);
	TestTrue(TEXT("New run restores the boss"), Boss->IsAliveForEncounter());

	UKapsDungeonKeySubsystem* Keys = GameInstance->GetSubsystem<UKapsDungeonKeySubsystem>();
	AKapsDungeonKeyGate* Gate = World->SpawnActor<AKapsDungeonKeyGate>();
	if (!TestNotNull(TEXT("Dungeon key subsystem"), Keys) || !TestNotNull(TEXT("Elixir gate"), Gate))
	{
		return false;
	}
	TestTrue(TEXT("Elixir gate locks when no keys are owned"), Gate->IsCombatLocked());
	FKapsDungeonKeyState Unlocked;
	Unlocked.bHasCorpseKey = true;
	Keys->RestoreKeyState(Unlocked);
	TestTrue(TEXT("One key leaves the elixir gate locked"), Gate->IsCombatLocked());
	Unlocked.bHasBossKey = true;
	Keys->RestoreKeyState(Unlocked);
	TestFalse(TEXT("Both keys open the elixir gate"), Gate->IsCombatLocked());
	Keys->ResetKeys();
	TestTrue(TEXT("Reset closes the elixir gate"), Gate->IsCombatLocked());
	Keys->RestoreKeyState(Unlocked);
	TestFalse(TEXT("Loading both keys reopens the elixir gate"), Gate->IsCombatLocked());

	UKapsCheckpointSave* Snapshot = NewObject<UKapsCheckpointSave>();
	Snapshot->Version = 1;
	Snapshot->Revision = 42;
	Snapshot->Health = 65.0f;
	Snapshot->MapPackage = TEXT("/Game/Maps/KapsTaskRoute");
	Snapshot->RespawnTransform.SetLocation(FVector(100.0, 200.0, 110.0));
	Snapshot->Dungeon = Next;
	Snapshot->Keys = Unlocked;
	Snapshot->Loot = Loot->GetLootState();
	Snapshot->SideQuest = EKapsSideQuestStage::Completed;
	Snapshot->Needs.Satiety = 80.0f;
	Snapshot->Needs.Fatigue = 0.0f;
	TArray<uint8> Data;
	if (!TestTrue(TEXT("Checkpoint serializes"), UGameplayStatics::SaveGameToMemory(Snapshot, Data)))
	{
		return false;
	}
	const UKapsCheckpointSave* Loaded = Cast<UKapsCheckpointSave>(UGameplayStatics::LoadGameFromMemory(Data));
	if (!TestNotNull(TEXT("Checkpoint deserializes as its native type"), Loaded))
	{
		return false;
	}
	TestEqual(TEXT("Checkpoint preserves health"), Loaded->Health, 65.0f);
	TestEqual(TEXT("Checkpoint preserves respawn transform"), Loaded->RespawnTransform.GetLocation(), FVector(100.0, 200.0, 110.0));
	TestTrue(TEXT("Checkpoint preserves boss defeat and next day"), Loaded->Dungeon.Day == 2 && Loaded->Dungeon.DefeatedBosses.Contains(BossId));
	TestTrue(TEXT("Checkpoint preserves both keys"), Loaded->Keys.bHasCorpseKey && Loaded->Keys.bHasBossKey);
	TestTrue(TEXT("Checkpoint preserves chest and silver"), Loaded->Loot.OpenedChestIds.Contains(ChestId) && Loaded->Loot.Silver == 10);
	TestTrue(TEXT("Checkpoint preserves quest outcome"), Loaded->SideQuest == EKapsSideQuestStage::Completed);
	TestEqual(TEXT("Checkpoint preserves satiety"), Loaded->Needs.Satiety, 80.0f);
	TestEqual(TEXT("Checkpoint stores rested fatigue"), Loaded->Needs.Fatigue, 0.0f);

	UKapsNeedsSubsystem* Needs = GameInstance->GetSubsystem<UKapsNeedsSubsystem>();
	if (!TestNotNull(TEXT("Tavern needs subsystem"), Needs))
	{
		return false;
	}
	TestTrue(TEXT("Being full prevents a charge"), Needs->TryBuyMeal(5) == EKapsMealResult::AlreadyFull);
	Needs->ChangeNeeds(-25.0f, 20.0f);
	TestTrue(TEXT("Hungry player buys a meal"), Needs->TryBuyMeal(5) == EKapsMealResult::Served);
	TestEqual(TEXT("Meal fills satiety"), Needs->GetNeedsState().Satiety, 100.0f);
	TestEqual(TEXT("Meal charges exactly once"), Loot->GetSilver(), 5);
	TestEqual(TEXT("Eating does not alter fatigue"), Needs->GetNeedsState().Fatigue, 20.0f);
	return true;
}

#if WITH_EDITOR

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FWriteKapsTestCheckpoint, FAutomationTestBase*, Test);

bool FWriteKapsTestCheckpoint::Update()
{
	UWorld* World = GEditor->PlayWorld;
	ACharacter* Player = World ? UGameplayStatics::GetPlayerCharacter(World, 0) : nullptr;
	if (!Test->TestNotNull(TEXT("The test route spawns the player in PIE"), Player))
	{
		return true;
	}

	TActorIterator<AKapsTavernBed> Beds(World);
	if (!Test->TestTrue(TEXT("Test route contains a tavern bed"), static_cast<bool>(Beds)))
	{
		return true;
	}

	UGameInstance* Game = World->GetGameInstance();
	UKapsCheckpointSubsystem* Checkpoint = Game->GetSubsystem<UKapsCheckpointSubsystem>();
	UKapsLootSubsystem* Loot = Game->GetSubsystem<UKapsLootSubsystem>();
	UKapsDungeonKeySubsystem* Keys = Game->GetSubsystem<UKapsDungeonKeySubsystem>();
	UKapsNeedsSubsystem* Needs = Game->GetSubsystem<UKapsNeedsSubsystem>();
	UKapsDungeonDaySubsystem* Day = Game->GetSubsystem<UKapsDungeonDaySubsystem>();

	Loot->GrantSilver(41);
    Test->TestTrue(TEXT("Buy sword from table before sleeping"),Loot->BuySword(TEXT("IronSword")));
    Loot->AssignSword(TEXT("IronSword"),true);
    Loot->BuyPotion(5);
    Loot->GrantResource(TEXT("Scrap"),3);
    FKapsDungeonKeyState KeyState;
	KeyState.bHasCorpseKey = true;
	Keys->RestoreKeyState(KeyState);
	Needs->ChangeNeeds(-25.0f, 20.0f);
	Player->SetActorLocation(Beds->GetActorLocation() + FVector(80.0, 0.0, 100.0),
		false, nullptr, ETeleportType::TeleportPhysics);

	if (Test->TestTrue(TEXT("Bed saves a checkpoint and advances the day"), Beds->TryInteract(Player)))
	{
		Test->TestEqual(TEXT("Day after sleep"), Day->GetDay(), 2);
		Test->TestEqual(TEXT("Sleep clears fatigue"), Needs->GetNeedsState().Fatigue, 0.0f);
		Test->TestTrue(TEXT("Checkpoint can be read from its isolated slot"), Checkpoint->HasCheckpoint());
		Loot->ResetLoot();
        Loot->GrantSilver(75);
		KeyState.bHasBossKey = true;
		Keys->RestoreKeyState(KeyState);
		Test->TestTrue(TEXT("Continue opens the saved map"), Checkpoint->TryLoadCheckpoint());
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FReadKapsTestCheckpoint, FAutomationTestBase*, Test);

bool FReadKapsTestCheckpoint::Update()
{
	UWorld* World = GEditor->PlayWorld;
	ACharacter* Player = World ? UGameplayStatics::GetPlayerCharacter(World, 0) : nullptr;
	if (!Test->TestNotNull(TEXT("A pawn is available after loading"), Player))
	{
		return true;
	}

	TActorIterator<AKapsTavernBed> Beds(World);
	if (!Test->TestTrue(TEXT("Bed present after travel"), static_cast<bool>(Beds)))
	{
		return true;
	}
	UGameInstance* Game = World->GetGameInstance();
	Test->TestEqual(TEXT("Post-checkpoint silver is rolled back"), Game->GetSubsystem<UKapsLootSubsystem>()->GetSilver(), 20);
	const auto* Loot = Game->GetSubsystem<UKapsLootSubsystem>();
    Test->TestEqual(TEXT("Checkpoint restores the left hand"),Loot->GetActiveSword(), FName(TEXT("IronSword")));
    Test->TestEqual(TEXT("Checkpoint restores non-currency resources"),Loot->GetLootState().Resources.FindRef(TEXT("Scrap")),3);
    Test->TestEqual(TEXT("Checkpoint restores the potion slot"),Loot->GetLootState().Potions,1);
    Test->TestTrue(TEXT("Post-checkpoint key is rolled back"), !Game->GetSubsystem<UKapsDungeonKeySubsystem>()->HasKey(EKapsDungeonKey::Boss));
	Test->TestTrue(TEXT("Checkpoint respawns the player near the bed"),
		FVector::Dist2D(Player->GetActorLocation(), Beds->GetActorLocation()) < 160.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKapsCheckpointPlayTest, "KapsWorld.Checkpoint.TavernPIE",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKapsCheckpointPlayTest::RunTest(const FString& Parameters)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("KapsIsolatedCheckpointTest")) ||
		!FPaths::ProjectSavedDir().Contains(TEXT("KapsCheckpointQA")))
	{
		AddInfo(TEXT("Skipped disk checkpoint test. Launch with -KapsIsolatedCheckpointTest and an isolated KapsCheckpointQA user directory."));
		return true;
	}

	FAutomationEditorCommonUtils::LoadMap(TEXT("/Game/Maps/KapsTaskRoute"));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FWriteKapsTestCheckpoint(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FReadKapsTestCheckpoint(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif

#endif
