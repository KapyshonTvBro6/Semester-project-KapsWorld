#include "KapsWorld/Tavern/KapsWoodlot.h"
#include "KapsWorld/Quests/KapsSideQuestSubsystem.h"
#include "KapsWorld/UI/KapsDemoFlow.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "UObject/ConstructorHelpers.h"

AKapsWoodlot::AKapsWoodlot()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Tree(TEXT("/Game/KapsWorld/Art/Tree/mdvl_nature_deadtree_01.mdvl_nature_deadtree_01"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Logs(TEXT("/Game/KapsWorld/Art/Logs/mdvl_nature_log_01.mdvl_nature_log_01"));
    Visual->SetStaticMesh(Tree.Object);
    Visual->SetRelativeScale3D(FVector(.55));
    FelledMesh=Logs.Object;
}
void AKapsWoodlot::BeginPlay()
{
    Super::BeginPlay();
    const auto Stage=GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>()->GetJob(Mission).Stage;
    if (FelledMesh && (Stage==EKapsJobStage::Ready || Stage==EKapsJobStage::Paid)) Visual->SetStaticMesh(FelledMesh);
}

FText AKapsWoodlot::GetInteractionPrompt() const { return FText::FromString(TEXT("E — заготовить дрова")); }

bool AKapsWoodlot::UseStation(ACharacter* Player,FText& Result)
{
    if (Step!=INDEX_NONE) return false;
    auto* Quests=GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>();
    const auto Job=Quests->GetJob(Mission);
    if (Job.Stage!=EKapsJobStage::Active) Result=FText::FromString(Job.Stage==EKapsJobStage::Ready ? TEXT("Дрова готовы. Возвращайся к кузнецу.") : TEXT("Здесь заготавливают дрова по поручению кузнеца."));
    else if (!Quests->HasToolEquipped(Player,Job.ToolId)) Result=FText::FromString(TEXT("Открой I, экипируй топор и выбери первый слот."));
    else
    {
        Step=0; BeganFrame=GFrameCounter; NextKey();
        Result=FText::FromString(TEXT("Рубка началась"));return true;
    }
    GetWorld()->GetSubsystem<UKapsDemoFlow>()->NotifyPickup(Result);
    return false;
}

void AKapsWoodlot::NextKey()
{
    Required=FMath::RandBool() ? EKeys::E : EKeys::R;
    Deadline=GetWorld()->GetTimeSeconds()+FMath::Max(.1f,SecondsPerKey);
    GetWorld()->GetSubsystem<UKapsDemoFlow>()->ShowChallenge(this,FText::Format(FText::FromString(TEXT("{0}   ·   Рубка   {1} / {2}")),Required.GetDisplayName(),FText::AsNumber(Step+1),FText::AsNumber(Presses)));
}

void AKapsWoodlot::Finish(bool bSuccess)
{
    Step=INDEX_NONE;
    auto* Flow=GetWorld()->GetSubsystem<UKapsDemoFlow>();
    Flow->ShowChallenge(this,FText::GetEmpty());
    if (bSuccess)
    {
        auto* Quests=GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>();
        if (Quests->RecordObjective(Mission))
        {
            if (FelledMesh && Quests->GetJob(Mission).Stage==EKapsJobStage::Ready) Visual->SetStaticMesh(FelledMesh);
            OnChop(Presses,true);
            Flow->NotifyPickup(FText::FromString(Quests->GetJob(Mission).Stage==EKapsJobStage::Ready ? TEXT("Дрова заготовлены. Вернись к кузнецу.") : TEXT("Связка дров готова.")));
        }
    }
    else Flow->NotifyPickup(FText::FromString(TEXT("Рубка прервана. Нажми E у дерева, чтобы начать снова.")));
}

void AKapsWoodlot::Tick(float Dt)
{
    Super::Tick(Dt);
    if (Step==INDEX_NONE || BeganFrame==GFrameCounter) return;
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Player=PC ? PC->GetCharacter() : nullptr;
    auto* Quests=GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>();
    auto* Flow=GetWorld()->GetSubsystem<UKapsDemoFlow>();
    if (!Player || GetDistanceTo(Player)>InteractionRadius || Flow->Screen!=EKapsDemoScreen::Playing || Flow->HasItemPanel() ||
        !Quests->HasToolEquipped(Player,Quests->GetJob(Mission).ToolId) || GetWorld()->GetTimeSeconds()>Deadline) { Finish(false);return; }
    if (PC->WasInputKeyJustPressed(Required==EKeys::E ? EKeys::R : EKeys::E)) { Finish(false);return; }
    if (!PC->WasInputKeyJustPressed(Required)) return;
    ++Step;
    if (Step>=FMath::Max(1,Presses)) Finish(true);
    else { OnChop(Step,false);NextKey(); }
}

