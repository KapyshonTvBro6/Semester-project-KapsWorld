#include "KapsWorld/Tavern/KapsWoodlot.h"
#include "KapsWorld/Quests/KapsSideQuestSubsystem.h"
#include "KapsWorld/UI/KapsDemoFlow.h"
#include "Animation/AnimMontage.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "UObject/ConstructorHelpers.h"

AKapsWoodlot::AKapsWoodlot()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Tree(TEXT("/Game/KapsWorld/Art/Tree/mdvl_nature_deadtree_01.mdvl_nature_deadtree_01"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Logs(TEXT("/Game/KapsWorld/Art/Logs/mdvl_nature_log_01.mdvl_nature_log_01"));
    static ConstructorHelpers::FObjectFinder<UAnimMontage> Chop(TEXT("/Game/KapsWorld/Combat/AM_SwordStrike.AM_SwordStrike"));
    Visual->SetStaticMesh(Tree.Object);
    Visual->SetRelativeScale3D(FVector(.55));
    FelledMesh=Logs.Object;
    ChopMontage=Chop.Object;
}
void AKapsWoodlot::BeginPlay()
{
    Super::BeginPlay();
    RefreshTree();
}

void AKapsWoodlot::RefreshTree()
{
    if (bDeliveryStation) return;
    const auto Job = GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>()->GetJob(Mission);
    const auto Tree = Job.Woodlots.FindRef(TreeId);
    if (Tree.bFelled || (Job.Trees == 0 && (Job.Stage == EKapsJobStage::Ready || Job.Stage == EKapsJobStage::Paid)))
    {
        if (auto* Mesh = Tree.Splits >= Job.SplitsPerTree && SplitMesh ? SplitMesh.Get() : FelledMesh.Get())
            Visual->SetStaticMesh(Mesh);
        Visual->SetVisibility(!Tree.bFelled || Tree.Collected < Job.BundlesPerTree);
    }
}

FText AKapsWoodlot::GetInteractionPrompt() const
{
    if (bDeliveryStation) return FText::FromString(TEXT("E — отнести охапку в поленницу"));
    const auto Job = GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>()->GetJob(Mission);
    const auto Tree = Job.Woodlots.FindRef(TreeId);
    if (!Tree.bFelled) return FText::FromString(TEXT("E — срубить дерево"));
    if (Tree.Splits < Job.SplitsPerTree) return FText::FromString(TEXT("E — разделать ствол"));
    return FText::FromString(Tree.Collected < Job.BundlesPerTree ? TEXT("E — взять охапку") : TEXT("Дрова собраны"));
}

bool AKapsWoodlot::UseStation(ACharacter* Player, FText& Result)
{
    if (Step != INDEX_NONE) return false;
    auto* Quests = GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>();
    auto* Flow = GetWorld()->GetSubsystem<UKapsDemoFlow>();
    const auto Job = Quests->GetJob(Mission);
    const auto Tree = Job.Woodlots.FindRef(TreeId);
    bool Success = false;
    if (bDeliveryStation)
    {
        Success = Quests->DeliverWood(Mission);
        Result = FText::FromString(Success ? TEXT("Охапка в поленнице") : TEXT("Сначала возьми охапку у разделанного дерева."));
    }
    else if (Job.Stage != EKapsJobStage::Active)
    {
        Result = FText::FromString(TEXT("Здесь заготавливают дрова по поручению кузнеца."));
    }
    else if (Tree.bFelled && Tree.Splits >= Job.SplitsPerTree)
    {
        Success = Quests->CollectWood(Mission, TreeId);
        Result = FText::FromString(Success ? TEXT("Отнеси охапку в поленницу у кузнеца.") :
            Tree.Collected >= Job.BundlesPerTree ? TEXT("Все дрова с этого дерева собраны.") : TEXT("Сначала отнеси охапку, которую уже несёшь."));
        RefreshTree();
    }
    else if (!Quests->HasToolEquipped(Player, Job.ToolId))
    {
        Result = FText::FromString(TEXT("Открой I, экипируй топор и выбери первый слот."));
    }
    else
    {
        Step = 0;
        BeganFrame = GFrameCounter;
        bHolding = Tree.bFelled;
        NextKey(bHolding);
        return true;
    }
    Flow->NotifyPickup(Result, TEXT("Quest"));
    return Success;
}

void AKapsWoodlot::NextKey(bool bHold)
{
    static const FKey Keys[] = {EKeys::Q, EKeys::E, EKeys::R, EKeys::F};
    FKey Next;
    do { Next = Keys[FMath::RandRange(bHold ? 0 : 1, 3)]; } while (Next == Required);
    Required = Next;
    HoldStarted = -1;
    ShownTenths = INDEX_NONE;
    Deadline = GetWorld()->GetTimeSeconds() + FMath::Max(.1f, SecondsPerKey);
    if (!bHold)
    {
        GetWorld()->GetSubsystem<UKapsDemoFlow>()->ShowChallenge(this,
            FText::Format(FText::FromString(TEXT("{0} · Срубить дерево · {1} / {2}")),
            Required.GetDisplayName(), FText::AsNumber(Step + 1), FText::AsNumber(Presses)));
    }
}

void AKapsWoodlot::Finish(bool bSuccess)
{
    Step = INDEX_NONE;
    Required = FKey();
    auto* Flow = GetWorld()->GetSubsystem<UKapsDemoFlow>();
    Flow->ShowChallenge(this, FText::GetEmpty());
    if (!bSuccess)
    {
        Flow->NotifyPickup(FText::FromString(TEXT("Рубка прервана. Нажми E у дерева, чтобы продолжить.")), TEXT("Quest"));
        return;
    }

    auto* Quests = GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>();
    const auto Job = Quests->GetJob(Mission);
    const bool Completed = bHolding ? Quests->SplitTree(Mission, TreeId) :
        Job.Trees > 0 ? Quests->FellTree(Mission, TreeId) : Quests->RecordObjective(Mission);
    if (!Completed) return;
    RefreshTree();
    if (ChopMontage)
        if (auto* Player = GetWorld()->GetFirstPlayerController()->GetCharacter())
            Player->PlayAnimMontage(ChopMontage);
    const auto Tree = Quests->GetJob(Mission).Woodlots.FindRef(TreeId);
    OnChop(bHolding ? Tree.Splits : Presses, true);
    if (bHolding && Tree.Splits >= Job.SplitsPerTree)
        Flow->NotifyPickup(FText::FromString(TEXT("Дрова готовы. Возьми одну охапку.")), TEXT("Quest"));
}

void AKapsWoodlot::Tick(float Dt)
{
    Super::Tick(Dt);
    if (Step == INDEX_NONE || BeganFrame == GFrameCounter) return;
    auto* PC = GetWorld()->GetFirstPlayerController();
    auto* Player = PC ? PC->GetCharacter() : nullptr;
    auto* Quests = GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>();
    auto* Flow = GetWorld()->GetSubsystem<UKapsDemoFlow>();
    const auto Job = Quests->GetJob(Mission);
    const double Now = GetWorld()->GetTimeSeconds();
    if (!Player || GetDistanceTo(Player) > InteractionRadius || Flow->Screen != EKapsDemoScreen::Playing ||
        Flow->HasItemPanel() || !Quests->HasToolEquipped(Player, Job.ToolId))
    {
        Finish(false);
        return;
    }
    if (!bHolding)
    {
        const auto WrongKey = [PC, this](const FKey& Key) { return Key != Required && PC->WasInputKeyJustPressed(Key); };
        if (Now > Deadline || WrongKey(EKeys::E) || WrongKey(EKeys::R) || WrongKey(EKeys::F))
        {
            Finish(false);
            return;
        }
        if (!PC->WasInputKeyJustPressed(Required)) return;
        if (++Step >= FMath::Max(1, Presses)) Finish(true);
        else { OnChop(Step, false); NextKey(false); }
        return;
    }

    if (PC->WasInputKeyJustPressed(Required)) HoldStarted = Now;
    if (HoldStarted >= 0 && !PC->IsInputKeyDown(Required))
    {
        Finish(false);
        return;
    }
    const double Remaining = HoldStarted < 0 ? Job.HoldSeconds : Job.HoldSeconds - (Now - HoldStarted);
    if (Remaining <= 0)
    {
        Finish(true);
        return;
    }
    const int32 Tenths = FMath::CeilToInt(Remaining * 10);
    if (Tenths != ShownTenths)
    {
        ShownTenths = Tenths;
        const auto Tree = Job.Woodlots.FindRef(TreeId);
        Flow->ShowChallenge(this, FText::Format(FText::FromString(TEXT("Зажмите {0} · {1} с · Удар {2} / {3}")),
            Required.GetDisplayName(), FText::FromString(FString::Printf(TEXT("%.1f"), Tenths / 10.f)),
            FText::AsNumber(Tree.Splits + 1), FText::AsNumber(Job.SplitsPerTree)));
    }
}
