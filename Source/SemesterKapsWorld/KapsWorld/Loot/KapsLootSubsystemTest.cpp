#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/GameInstance.h"
#include "KapsWorld/Tavern/KapsNeedsSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKapsLootStateTest, "KapsWorld.Loot.RunState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKapsLootStateTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UKapsLootSubsystem* Loot = NewObject<UKapsLootSubsystem>(GameInstance);
	const FName Bow(TEXT("Bow"));
	const FName Chest(TEXT("Dungeon.SideRoom"));

	TestFalse(TEXT("New run cannot spend more silver than it has"), Loot->TrySpendSilver(1));
	TestFalse(TEXT("Negative grant is rejected"), Loot->GrantSilver(-5));
	TestTrue(TEXT("A 10-silver drop is credited"), Loot->GrantSilver(10));
	TestTrue(TEXT("A valid chest grants both rewards"), Loot->TryClaimChest(Chest, 10, Bow));
	TestEqual(TEXT("Silver reflects the drop and the chest"), Loot->GetSilver(), 20);
	TestTrue(TEXT("Chest reward is available to the smith"), Loot->GetWeaponIds().Contains(Bow));
	TestTrue(TEXT("Chest is marked opened"), Loot->IsChestOpened(Chest));
	TestFalse(TEXT("The same chest cannot award anything again"), Loot->TryClaimChest(Chest, 10, Bow));
	TestFalse(TEXT("Taking a duplicate weapon cannot add a second copy"), Loot->AddWeapon(Bow));
	TestEqual(TEXT("Duplicate claims do not change silver"), Loot->GetSilver(), 20);
	TestEqual(TEXT("Weapon remains unique"), Loot->GetWeaponIds().Num(), 1);
	TestTrue(TEXT("A transaction can spend exactly the current balance"), Loot->TrySpendSilver(20));
	TestFalse(TEXT("The balance cannot go below zero"), Loot->TrySpendSilver(1));

	const FKapsLootState Checkpoint = Loot->GetLootState();
	Loot->ResetLoot();
	TestFalse(TEXT("New run reenables the chest"), Loot->IsChestOpened(Chest));
	TestFalse(TEXT("New run clears loot weapons"), Loot->GetWeaponIds().Contains(Bow));
	Loot->RestoreLootState(Checkpoint);
	TestFalse(TEXT("Checkpoint keeps opened chest unavailable"), Loot->TryClaimChest(Chest, 10, Bow));
	TestTrue(TEXT("Checkpoint restores the weapon ID"), Loot->GetWeaponIds().Contains(Bow));
	TestTrue(TEXT("A sale can remove an acquired weapon"), Loot->RemoveWeapon(Bow));
	TestFalse(TEXT("A second sale cannot remove it again"), Loot->RemoveWeapon(Bow));
	TestTrue(TEXT("Balance can use its maximum representable value"), Loot->GrantSilver(MAX_int32));
	TestFalse(TEXT("The balance cannot overflow"), Loot->GrantSilver(1));
    auto* Needs = NewObject<UKapsNeedsSubsystem>(GameInstance);
    FKapsNeedsState NeedsState;
    for (auto Border : {TPair<float,float>{79.99f,0}, {80,.05f}, {84.99f,.05f}, {85,.10f}, {89.99f,.10f}, {90,.15f}, {94.99f,.15f}, {95,.20f}, {100,.20f}})
    {
        NeedsState.Satiety = Border.Key;
        Needs->RestoreNeedsState(NeedsState);
        TestTrue(FString::Printf(TEXT("Healing fraction at %.2f"),Border.Key),FMath::IsNearlyEqual(Needs->GetRecoveryFraction(),Border.Value));
    }
	return true;
}
#endif
