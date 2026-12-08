#include "KapsWorld/Quests/KapsSideQuestSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/GameInstance.h"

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
#endif
