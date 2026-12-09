#include "KapsWorld/Quests/KapsSideQuestSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKapsSideQuestProgressTest, "KapsWorld.Quests.SideQuestProgress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKapsSideQuestProgressTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UKapsSideQuestSubsystem* Quest = NewObject<UKapsSideQuestSubsystem>(GameInstance);

	TestTrue(TEXT("A new game offers the quest"), Quest->GetStage() == EKapsSideQuestStage::Available);
	TestFalse(TEXT("The token cannot be collected before accepting"), Quest->TryCollectToken());
	TestFalse(TEXT("An unaccepted quest cannot be turned in"), Quest->TryTurnIn());
	TestFalse(TEXT("Skipping the quest grants no recommendation"), Quest->HasGuildRecommendation());
	const FText NormalEnding = Quest->GetElixirEpilogue();
	TestFalse(TEXT("The normal ending has text"), NormalEnding.IsEmpty());

	TestTrue(TEXT("The quest can be accepted once"), Quest->TryAccept());
	TestFalse(TEXT("Accepting again does not advance the quest"), Quest->TryAccept());
	TestFalse(TEXT("An accepted quest requires the token before turn-in"), Quest->TryTurnIn());
	TestTrue(TEXT("The accepted quest permits token pickup"), Quest->TryCollectToken());
	TestFalse(TEXT("The same token cannot be collected twice"), Quest->TryCollectToken());
	TestFalse(TEXT("Finding the token alone grants no recommendation"), Quest->HasGuildRecommendation());
	TestTrue(TEXT("An unfinished quest keeps the normal ending"), Quest->GetElixirEpilogue().EqualTo(NormalEnding));

	const EKapsSideQuestStage SavedStage = Quest->GetStage();
	TestTrue(TEXT("Turning in the token completes the quest"), Quest->TryTurnIn());
	TestFalse(TEXT("Turn-in cannot be repeated"), Quest->TryTurnIn());
	TestTrue(TEXT("The completed quest grants the guild recommendation"), Quest->HasGuildRecommendation());
	const FText SpecialEnding = Quest->GetElixirEpilogue();
	TestFalse(TEXT("The special ending has text"), SpecialEnding.IsEmpty());
	TestFalse(TEXT("The recommendation changes the epilogue"), SpecialEnding.EqualTo(NormalEnding));

	Quest->RestoreStage(SavedStage);
	TestTrue(TEXT("Restoring the saved stage restores token ownership"), Quest->GetStage() == EKapsSideQuestStage::TokenFound);
	TestFalse(TEXT("Restoring an unfinished stage removes the recommendation"), Quest->HasGuildRecommendation());
	TestFalse(TEXT("A checkpoint with the token does not allow a second pickup"), Quest->TryCollectToken());
	TestTrue(TEXT("The restored token can be turned in"), Quest->TryTurnIn());
	TestTrue(TEXT("The special epilogue is restored after turn-in"), Quest->GetElixirEpilogue().EqualTo(SpecialEnding));

	Quest->ResetForNewRun();
	TestTrue(TEXT("Starting a new game offers the quest again"), Quest->GetStage() == EKapsSideQuestStage::Available);
	TestFalse(TEXT("Starting a new game clears the recommendation"), Quest->HasGuildRecommendation());
	TestTrue(TEXT("Starting a new game restores the normal epilogue"), Quest->GetElixirEpilogue().EqualTo(NormalEnding));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKapsTownJobOffersTest, "KapsWorld.Quests.TownJobOffers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKapsTownJobOffersTest::RunTest(const FString& Parameters)
{
	UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	ON_SCOPE_EXIT
	{
		World->BeginTearingDown();
		Instance->Shutdown();
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};
	UKapsSideQuestSubsystem* Quests = Instance->GetSubsystem<UKapsSideQuestSubsystem>();
	UKapsLootSubsystem* Loot = Instance->GetSubsystem<UKapsLootSubsystem>();
	FKapsJob Wolf;
	Wolf.Id = TEXT("WolfHunt");
	Wolf.ToolId = NAME_None;
	Wolf.DefeatTarget = TEXT("Wolf");
	Wolf.Objectives = 2;
	Wolf.MinSilver = Wolf.MaxSilver = 18;
	FKapsJob Skeleton = Wolf;
	Skeleton.Id = TEXT("SkeletonPatrol");
	Skeleton.DefeatTarget = TEXT("Skeleton");
	const TArray<FKapsJob> Pool = {Wolf, Skeleton};
	const TArray<FKapsJob> Offers = Quests->GetJobOffers(Pool, 2);
	if (!TestEqual(TEXT("Two eligible offers are displayed"), Offers.Num(), 2)) return false;
	const int32 Seed = Quests->GetJobSeed();
	const auto BeforeAccept = Quests->GetJobs();
	Quests->RestoreJobs(BeforeAccept, Seed);
	TestTrue(TEXT("Loading preserves offer order"), Quests->GetJobOffers(Pool, 2)[0].Id == Offers[0].Id);
	TestTrue(TEXT("Can accept an eligible hunt"), Quests->AcceptJobFrom(Wolf, FText::FromString(TEXT("Guard"))));
	Quests->RecordDefeatObjective(TEXT("Skeleton"));
	TestEqual(TEXT("Unrelated kills do not advance the hunt"), Quests->GetJob(Wolf.Id).Progress, 0);
	Quests->RecordDefeatObjective(Wolf.DefeatTarget);
	const auto MidHunt = Quests->GetJobs();
	Quests->RecordDefeatObjective(Wolf.DefeatTarget);
	TestTrue(TEXT("Hunt can be paid once"), Quests->ClaimJob(Wolf.Id));
	TestFalse(TEXT("Repeated turn-in is rejected"), Quests->ClaimJob(Wolf.Id));
	TestEqual(TEXT("Only one payout is credited"), Loot->GetSilver(), 18);
	TestTrue(TEXT("Pool offers the remaining unpaid hunt"), Quests->GetJobOffers(Pool, 2)[0].Id == Skeleton.Id);
	Quests->AcceptJob(Skeleton);
	Quests->RecordDefeatObjective(Skeleton.DefeatTarget);
	Quests->RecordDefeatObjective(Skeleton.DefeatTarget);
	Quests->ClaimJob(Skeleton.Id);
	TestEqual(TEXT("A finished pool starts a new cycle"), Quests->GetJobOffers(Pool, 2).Num(), 2);
	Quests->RestoreJobs(MidHunt, Seed);
	TestEqual(TEXT("Loading restores partial progress"), Quests->GetJob(Wolf.Id).Progress, 1);
	TestTrue(TEXT("Loading restores the original giver"), Quests->GetJob(Wolf.Id).Giver.EqualTo(FText::FromString(TEXT("Guard"))));

	FKapsJob Wood;
	Wood.Trees = 1;
	Wood.MinSilver = Wood.MaxSilver = 100;
	TestTrue(TEXT("Woodcutting loan is issued"), Quests->AcceptJob(Wood));
	TestTrue(TEXT("Loan is in the existing inventory"), Loot->GetWeaponIds().Contains(Wood.ToolId));
	TestTrue(TEXT("Tree can be felled once"), Quests->FellTree(Wood.Id, TEXT("TestTree")));
	TestFalse(TEXT("Same tree cannot be felled again"), Quests->FellTree(Wood.Id, TEXT("TestTree")));
	TestFalse(TEXT("Another tree cannot exceed the job limit"), Quests->FellTree(Wood.Id, TEXT("ExtraTree")));
	TestFalse(TEXT("Unsplit wood cannot be collected"), Quests->CollectWood(Wood.Id, TEXT("TestTree")));
	for (int32 Index = 0; Index < 6; ++Index)
		TestTrue(TEXT("Registered a split"), Quests->SplitTree(Wood.Id, TEXT("TestTree")));
	TestTrue(TEXT("One bundle can be carried"), Quests->CollectWood(Wood.Id, TEXT("TestTree")));
	const auto Carrying = Quests->GetJobs();
	TestFalse(TEXT("Two bundles cannot be carried"), Quests->CollectWood(Wood.Id, TEXT("TestTree")));
	TestTrue(TEXT("Delivered first bundle"), Quests->DeliverWood(Wood.Id));
	Quests->RestoreJobs(Carrying, Seed);
	TestTrue(TEXT("Restore brings back the carried bundle"), Quests->GetJob(Wood.Id).bCarryingWood);
	TestTrue(TEXT("Restored bundle can be delivered"), Quests->DeliverWood(Wood.Id));
	TestFalse(TEXT("One bundle cannot be delivered twice"), Quests->DeliverWood(Wood.Id));
	for (int32 Index = 1; Index < 6; ++Index)
	{
		TestTrue(TEXT("Pick up next bundle"), Quests->CollectWood(Wood.Id, TEXT("TestTree")));
		TestTrue(TEXT("Deliver next bundle"), Quests->DeliverWood(Wood.Id));
	}
	TestTrue(TEXT("Equip the borrowed axe"), Loot->EquipItem(Wood.ToolId));
	TestFalse(TEXT("The equipped axe blocks turn-in"), Quests->ClaimJob(Wood.Id));
	TestTrue(TEXT("Switch back to a sword"), Loot->EquipItem(TEXT("StarterSword")));
	const int32 SilverBefore = Loot->GetSilver();
	TestTrue(TEXT("Turn-in returns the loan"), Quests->ClaimJob(Wood.Id));
	TestFalse(TEXT("Second turn-in is rejected"), Quests->ClaimJob(Wood.Id));
	TestFalse(TEXT("Returned axe is removed"), Loot->GetWeaponIds().Contains(Wood.ToolId));
	TestEqual(TEXT("Silver is credited once"), Loot->GetSilver(), SilverBefore + 100);
	return true;
}
#endif
