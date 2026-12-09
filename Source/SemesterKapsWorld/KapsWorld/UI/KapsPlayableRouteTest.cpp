#include "Misc/AutomationTest.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Components/TextRenderComponent.h"
#include "KapsWorld/Tavern/KapsTavernStation.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "KapsWorld/AI/KapsEnemyBase.h"
#include "KapsWorld/Dungeon/KapsDungeonDaySubsystem.h"
#include "KapsWorld/Dungeon/KapsDungeonEnemySpawn.h"
#include "KapsWorld/Dungeon/KapsDungeonKeySubsystem.h"
#include "KapsWorld/Quests/KapsSideQuestSubsystem.h"
#include "KapsWorld/Save/KapsCheckpointSubsystem.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "KapsWorld/Tavern/KapsNeedsSubsystem.h"
#include "KapsWorld/UI/KapsDemoFlow.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "NavMesh/RecastNavMesh.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace
{
    ACharacter* RoutePlayer() { return GEditor->PlayWorld ? UGameplayStatics::GetPlayerCharacter(GEditor->PlayWorld,0) : nullptr; }

    void RouteKey(FKey Key, EInputEvent Event)
    {
        if (auto* Player = RoutePlayer())
            if (auto* Controller = Cast<APlayerController>(Player->GetController()))
                Controller->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,Event,FPlatformTime::Cycles64()));
    }

    void MovePlayer(FVector Position)
    {
        if (auto* Player = RoutePlayer())
            Player->SetActorLocation(Position,false,nullptr,ETeleportType::TeleportPhysics);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKapsPlayableRouteTest,"KapsWorld.Player.PlayableRoute",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKapsPlayableRouteTest::RunTest(const FString& Parameters)
{
    auto Step = [this](TFunction<void(ACharacter*)> Action,float Delay=.18f)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Action]()
        {
            if (auto* Player = RoutePlayer()) Action(Player);
            else AddError(TEXT("Missing possessed character in integration route"));
        },Delay));
    };
    auto Move = [&](FVector Where) { Step([Where](ACharacter*){MovePlayer(Where);}); };
    auto Tap = [&](FKey Key)
    {
        Step([Key](ACharacter*){RouteKey(Key,IE_Pressed);});
        Step([Key](ACharacter*){RouteKey(Key,IE_Released);},.09f);
    };
    auto ExpectMap = [&](FString Map)
    {
        Step([this,Map](ACharacter* P){ TestEqual(TEXT("Reached destination"),UGameplayStatics::GetCurrentLevelName(P,true),Map); },1.2f);
    };
    auto DialogueButton = [&](FName Name)
    {
        Step([this,Name](ACharacter* P)
        {
            TArray<UUserWidget*> Windows;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(P, Windows, UKapsDemoWidget::StaticClass());
            for (UUserWidget* Widget : Windows)
            {
                if (!Widget->GetWidgetFromName(TEXT("Speech"))) continue;
                UButton* Button = Cast<UButton>(Widget->GetWidgetFromName(Name));
                if (TestTrue(FString::Printf(TEXT("Dialogue offers %s"), *Name.ToString()), Button && Button->IsVisible()))
                    Button->OnClicked.Broadcast();
                return;
            }
            AddError(TEXT("Expected an open town dialogue"));
        });
    };
    auto Choose = [&](FString Caption, bool Sell = false)
    {
        Step([this,Caption,Sell](ACharacter* P)
        {
            TArray<UUserWidget*> Windows;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(P,Windows,UKapsDemoWidget::StaticClass());
            for (auto* Widget : Windows)
            {
                auto* List=Cast<UComboBoxString>(Widget->GetWidgetFromName(TEXT("Choices")));
                if (!List) continue;
                if (!TestTrue(TEXT("Catalog has the expected option"), List->FindOptionIndex(Caption)!=INDEX_NONE)) return;
                List->SetSelectedOption(Caption);
                auto* Panel=CastChecked<UKapsDemoWidget>(Widget);
                if (Sell) Panel->PanelSell(); else Panel->PanelPrimary();
                Panel->PanelClose();
                return;
            }
            AddError(TEXT("Expected an open equipment window"));
        });
    };
    auto KillBoss = [&](FName Id)
    {
        Step([this,Id](ACharacter* P)
        {
            for (TActorIterator<AKapsDungeonEnemySpawn> It(P->GetWorld());It;++It)
                if (It->SpawnId==Id && It->GetActiveEnemy())
                {
                    UGameplayStatics::ApplyDamage(It->GetActiveEnemy(),100000.f,P->GetController(),P,nullptr);
                    TestTrue(TEXT("Registered guardian defeat"),P->GetGameInstance()->GetSubsystem<UKapsDungeonDaySubsystem>()->IsEnemyDefeated(Id,true));
                    return;
                }
            AddError(FString::Printf(TEXT("Missing guardian %s"),*Id.ToString()));
        });
    };
    FAutomationEditorCommonUtils::LoadMap(TEXT("/Game/Maps/KapsTaskRoute"));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ExpectMap(TEXT("KapsTaskRoute"));
    const double NavStart = FPlatformTime::Seconds();
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([NavStart]()
    {
        if (auto* Player=RoutePlayer())
        {
            FNavLocation Location;
            auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(Player->GetWorld());
            if (Nav && Nav->ProjectPointToNavigation(FVector(-510,-2225,0),Location,FVector(100,100,200))) return true;
        }
        return FPlatformTime::Seconds()-NavStart>25;
    }));
    Step([this](ACharacter* P)
    {
        auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(P->GetWorld());
        for (TActorIterator<ARecastNavMesh> It(P->GetWorld());It;++It)
        {
            FNavLocation Start,End;
            const bool FoundStart=Nav && Nav->ProjectPointToNavigation(FVector(-510,-1125,0),Start,FVector(110,110,220),*It);
            const bool FoundEnd=Nav && Nav->ProjectPointToNavigation(FVector(-510,-2225,0),End,FVector(110,110,220),*It);
            AddInfo(FString::Printf(TEXT("PIE navigation: tiles=%d bounds=%s main=%s projected=%d/%d"),It->GetNumActiveTiles(),
                *It->GetBounds().ToString(),*GetNameSafe(Nav ? Nav->GetDefaultNavDataInstance() : nullptr),FoundStart,FoundEnd));
        }
        auto* Path=UNavigationSystemV1::FindPathToLocationSynchronously(P,FVector(-510,-1125,50),FVector(-510,-2225,50),P);
        TestTrue(TEXT("Navigation joins the first two sectors"),Path && Path->IsValid() && !Path->IsPartial());
    });
    Tap(EKeys::LeftMouseButton);
    Step([this](ACharacter* P){TestEqual(TEXT("Real primary input spends sword cost once"),P->GetGameInstance()->GetSubsystem<UKapsNeedsSubsystem>()->GetNeedsState().Satiety,95.f);});
    Move(FVector(-240,-3480,98));
    Step([this](ACharacter* P){TestEqual(TEXT("Approach opens lid without collecting"),P->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>()->GetSilver(),0);});
    Tap(EKeys::E); Tap(EKeys::E);
    Step([this](ACharacter* P){TestEqual(TEXT("Real chest grants seven silver"),P->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>()->GetSilver(),7);});
    Move(FVector(-1040,220,95)); Tap(EKeys::E); ExpectMap(TEXT("KapsTown"));
    Move(FVector(550,-540,95)); Tap(EKeys::E); DialogueButton(TEXT("Potion"));
    Step([this](ACharacter* P)
    {
        auto* Loot=P->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
        TestEqual(TEXT("Bought quick-slot potion"),Loot->GetLootState().Potions,1);
        Loot->GrantSilver(5);
        UGameplayStatics::ApplyDamage(P,50.f,nullptr,nullptr,nullptr);
    });
    DialogueButton(TEXT("Potion")); DialogueButton(TEXT("Close"));
    Step([this](ACharacter* P){ TestEqual(TEXT("Second purchase stacks in the quick slot"),P->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>()->GetPotionCount(),2); });
    Tap(EKeys::Q);
    Step([this](ACharacter* P){ TestEqual(TEXT("One dose remains"),P->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>()->GetPotionCount(),1); });
    Tap(EKeys::Q);
    Step([this](ACharacter* P)
    {
        auto* Loot=P->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
        TestEqual(TEXT("Quick slot consumed"),Loot->GetLootState().Potions,0);
        TestTrue(TEXT("Potion restores actual HP"),P->GetWorld()->GetSubsystem<UKapsDemoFlow>()->Health>50.f);
        Loot->GrantSilver(50);
    },.35f);
    Move(FVector(756,430,95));Tap(EKeys::E);DialogueButton(TEXT("Trade"));Choose(TEXT("Железный меч"));
    Step([this](ACharacter* P)
    {
        auto* Loot=P->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
        TestTrue(TEXT("Table sword purchased via actual smith"),Loot->GetOwnedSwords().Contains(TEXT("IronSword")));
        TestTrue(TEXT("Equip purchased sword"),Loot->EquipItem(TEXT("IronSword")));
        TestEqual(TEXT("Iron variant adds row damage"),Loot->GetDamageBonus(true),8.f);
    });
    Move(FVector(756,430,95));Tap(EKeys::E);DialogueButton(TEXT("Trade"));Choose(TEXT("Простой лук"));Tap(EKeys::Two);
    Step([this](ACharacter* P)
    {
        auto* Loot=P->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
        TestTrue(TEXT("Smith granted bow"),Loot->OwnsBow());
        TestTrue(TEXT("Slot two equips bow via player input"),P->GetWorld()->GetSubsystem<UKapsDemoFlow>()->BowHint.Contains(TEXT("•")));
    },.35f);
    Move(FVector(550,-540,95));Tap(EKeys::E);DialogueButton(TEXT("Trade"));Choose(TEXT("Базовая сила"));
    Step([this](ACharacter* P){TestEqual(TEXT("Guild training increases ranged damage"),P->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>()->GetDamageBonus(false),5.f);});
    Move(FVector(550,-540,95));Tap(EKeys::E);DialogueButton(TEXT("Trade"));Choose(TEXT("Максимум HP"));
    Step([this](ACharacter* P)
    {
        TestEqual(TEXT("Vitality trainer changes the existing HP maximum"),P->GetWorld()->GetSubsystem<UKapsDemoFlow>()->MaxHealth,110.f);
    },.35f);
    Move(FVector(756,430,95));Tap(EKeys::E);DialogueButton(TEXT("Trade"));Choose(TEXT("Железный меч"),true);
    Step([this](ACharacter* P)
    {
        const auto* Loot=P->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
        TestFalse(TEXT("Sale removes the iron sword"),Loot->GetOwnedSwords().Contains(TEXT("IronSword")));
        TestEqual(TEXT("Sale restores starter sword when active item is removed"),Loot->GetActiveSword(), FName(TEXT("StarterSword")));
        TestEqual(TEXT("Iron sells for half of its buying price"),Loot->GetSellPrice(TEXT("IronSword")) * 2,Loot->GetSwordPrice(TEXT("IronSword")));
    });
    Move(FVector(756,430,95));Tap(EKeys::E);DialogueButton(TEXT("Trade"));Choose(TEXT("Простой лук"),true);
    Step([this](ACharacter* P)
    {
        TestFalse(TEXT("Selling equipped bow returns to sword"),P->GetWorld()->GetSubsystem<UKapsDemoFlow>()->BowHint.Contains(TEXT("•")));
    },.35f);
    Move(FVector(-620,0,95));Tap(EKeys::E);ExpectMap(TEXT("KapsTaskRoute"));
    Step([this](ACharacter* P){
        TestEqual(TEXT("Travel preserves guild HP"),P->GetWorld()->GetSubsystem<UKapsDemoFlow>()->MaxHealth,110.f);
    });
    Move(FVector(1260,-400,95));Tap(EKeys::E);
    KillBoss(TEXT("TaskRoute.Boss"));Move(FVector(2150,290,95));
    Step([this](ACharacter* P){TestTrue(TEXT("Corpse interaction and dead boss grant both keys"),P->GetGameInstance()->GetSubsystem<UKapsDungeonKeySubsystem>()->HasBothKeys());});
    Move(FVector(2800,0,97));Tap(EKeys::E);ExpectMap(TEXT("KapsDepthTwo"));
    KillBoss(TEXT("Depth2.Guardian"));Move(FVector(3300,3300,98));Tap(EKeys::E);ExpectMap(TEXT("KapsDepthThree"));
    KillBoss(TEXT("Depth3.Guardian"));Move(FVector(4400,3300,98));
    Step([this](ACharacter* P)
    {
        const auto* Flow=P->GetWorld()->GetSubsystem<UKapsDemoFlow>();
        AddInfo(FString::Printf(TEXT("Elixir: screen=%d keys=%d boss=%d epilogue=%s"), int(Flow->Screen),P->GetGameInstance()->GetSubsystem<UKapsDungeonKeySubsystem>()->HasBothKeys(),P->GetGameInstance()->GetSubsystem<UKapsDungeonDaySubsystem>()->IsEnemyDefeated(TEXT("Depth3.Guardian"),true),*Flow->GetElixirEpilogue().ToString()));
        TestTrue(TEXT("Optional quest may be skipped and elixir yields family ending"),Flow->Screen==EKapsDemoScreen::Victory && Flow->GetElixirEpilogue().EqualTo(P->GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>()->GetElixirEpilogue()) && !Flow->GetElixirEpilogue().ToString().Contains(TEXT("графа")));
    },.35f);
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKapsRecommendationPIE,"KapsWorld.Player.GuildEnding",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKapsRecommendationPIE::RunTest(const FString& Parameters)
{
    auto Step = [this](TFunction<void(ACharacter*)> Action,float Delay=.18f)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Action]()
        {
            if (auto* Player = RoutePlayer()) Action(Player);
            else AddError(TEXT("Missing possessed character in integration route"));
        },Delay));
    };
    auto Move = [&](FVector Where) { Step([Where](ACharacter*){MovePlayer(Where);}); };
    auto Tap = [&](FKey Key)
    {
        Step([Key](ACharacter*){RouteKey(Key,IE_Pressed);});
        Step([Key](ACharacter*){RouteKey(Key,IE_Released);},.09f);
    };
    auto ExpectMap = [&](FString Map)
    {
        Step([this,Map](ACharacter* P){ TestEqual(TEXT("Reached destination"),UGameplayStatics::GetCurrentLevelName(P,true),Map); },1.2f);
    };
    FAutomationEditorCommonUtils::LoadMap(TEXT("/Game/Maps/KapsTaskRoute"));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ExpectMap(TEXT("KapsTaskRoute"));
    Move(FVector(-240,205,98));Tap(EKeys::E);
    Step([this](ACharacter* P){TestTrue(TEXT("Guild NPC accepts quest via E"),P->GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>()->GetStage()==EKapsSideQuestStage::Accepted);});
    Move(FVector(1280,-510,98));
    Step([this](ACharacter* P){TestTrue(TEXT("Independent token overlap advances quest"),P->GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>()->GetStage()==EKapsSideQuestStage::TokenFound);});
    Move(FVector(-240,205,98));Tap(EKeys::E);Tap(EKeys::E);
    Step([this](ACharacter* P)
    {
        auto* Game=P->GetGameInstance();
        TestTrue(TEXT("Repeated guild conversation leaves recommendation awarded"),Game->GetSubsystem<UKapsSideQuestSubsystem>()->HasGuildRecommendation());
        TestFalse(TEXT("Turn-in cannot repeat"),Game->GetSubsystem<UKapsSideQuestSubsystem>()->TryTurnIn());
        FKapsDungeonKeyState Keys;
        Keys.bHasBossKey=Keys.bHasCorpseKey=true;
        Game->GetSubsystem<UKapsDungeonKeySubsystem>()->RestoreKeyState(Keys);
        TestTrue(TEXT("Travel with recommendation"),Game->GetSubsystem<UKapsCheckpointSubsystem>()->Travel(P,TEXT("/Game/Maps/KapsDepthThree")));
    });
    ExpectMap(TEXT("KapsDepthThree"));
    Step([this](ACharacter* P)
    {
        for (TActorIterator<AKapsDungeonEnemySpawn> It(P->GetWorld());It;++It)
            if (It->SpawnId==TEXT("Depth3.Guardian") && It->GetActiveEnemy())
                UGameplayStatics::ApplyDamage(It->GetActiveEnemy(),100000.f,P->GetController(),P,nullptr);
    });
    Move(FVector(4400,3300,98));
    Step([this](ACharacter* P)
    {
        const auto* Flow=P->GetWorld()->GetSubsystem<UKapsDemoFlow>();
        TestTrue(TEXT("Elixir overlap opens the count ending"),Flow->Screen==EKapsDemoScreen::Victory && Flow->GetElixirEpilogue().ToString().Contains(TEXT("графа")));
        P->GetGameInstance()->GetSubsystem<UKapsCheckpointSubsystem>()->StartNewRun();
        TestFalse(TEXT("New run clears guild recommendation"),P->GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>()->HasGuildRecommendation());
    });
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
