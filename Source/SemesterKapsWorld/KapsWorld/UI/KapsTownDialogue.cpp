#include "KapsWorld/UI/KapsDemoFlow.h"
#include "KapsWorld/Tavern/KapsTavernStation.h"
#include "KapsWorld/Quests/KapsSideQuestSubsystem.h"
#include "KapsWorld/Dungeon/KapsDungeonDaySubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"

void UKapsDemoFlow::ShowChallenge(AActor* Source,const FText& Text)
{
    if (!Overlay || Screen != EKapsDemoScreen::Playing || (Text.IsEmpty() && ChallengeOwner.Get()!=Source)) return;
    ChallengeOwner = Text.IsEmpty() ? nullptr : Source;
    if (auto* Label=Cast<UTextBlock>(Overlay->GetWidgetFromName(TEXT("ChallengeText")))) Label->SetText(Text);
}

bool UKapsDemoFlow::OpenDialogue(AKapsTownService* NPC)
{
    if (!IsValid(NPC) || Screen!=EKapsDemoScreen::Playing || ItemPanel) return false;
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Class=LoadClass<UKapsDemoWidget>(nullptr,TEXT("/Game/KapsWorld/UI/WBP_Dialogue.WBP_Dialogue_C"));
    if (!PC || !Class) return false;
    ItemPanel=CreateWidget<UKapsDemoWidget>(PC,Class);
    if (!ItemPanel) return false;
    ItemPanel->BuildDialogue(NPC);
    ItemPanel->AddToViewport(120);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(ItemPanel->TakeWidget());
    PC->SetInputMode(Mode);
    return true;
}

void UKapsDemoWidget::BuildDialogue(AKapsTownService* NPC)
{
    Speaker=NPC;
    PanelKind=TEXT("Dialogue");
    CastChecked<UButton>(GetWidgetFromName(TEXT("Job")))->OnClicked.AddUniqueDynamic(this,&UKapsDemoWidget::DialogueJob);
    CastChecked<UButton>(GetWidgetFromName(TEXT("Trade")))->OnClicked.AddUniqueDynamic(this,&UKapsDemoWidget::DialogueTrade);
    CastChecked<UButton>(GetWidgetFromName(TEXT("Close")))->OnClicked.AddUniqueDynamic(this,&UKapsDemoWidget::PanelClose);
    RefreshDialogue();
}

void UKapsDemoWidget::RefreshDialogue()
{
    auto* NPC=Speaker.Get();
    if (!NPC) { PanelClose();return; }
    auto* Quests=GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>();
    const auto Info=NPC->bOffersJob ? Quests->PrepareJob(NPC->Job) : FKapsJobProgress();
    const bool Available=NPC->bOffersJob && Info.Stage==EKapsJobStage::Unaccepted &&
        GetGameInstance()->GetSubsystem<UKapsDungeonDaySubsystem>()->GetDay()==Info.Day;
    const bool Ready=Info.Stage==EKapsJobStage::Ready;
    auto Set=[this](FName Name,const FText& Text){ CastChecked<UTextBlock>(GetWidgetFromName(Name))->SetText(Text); };
    Set(TEXT("Title"),NPC->Speaker);
    FText Line=NPC->Greeting;
    if (Available || Ready) Line=FText::Format(FText::FromString(TEXT("{0}\nНаграда: {1} серебра.")),Ready ? NPC->Thanks : NPC->Greeting,FText::AsNumber(Info.Silver));
    else if (Info.Stage==EKapsJobStage::Active) Line=FText::Format(FText::FromString(TEXT("{0}\nГотово: {1} / {2}.")),NPC->Reminder,FText::AsNumber(Info.Progress),FText::AsNumber(Info.Goal));
    else if (Info.Stage==EKapsJobStage::Paid) Line=NPC->Thanks;
    else if (NPC->bOffersJob) Line=FText::FromString(TEXT("Сегодня работы нет. Загляни позже."));
    Set(TEXT("Speech"),Line);
    Set(TEXT("JobCaption"),FText::FromString(Ready ? TEXT("Сдать задание") : TEXT("Принять")));
    Set(TEXT("CloseCaption"),FText::FromString(Available ? TEXT("Отказаться") : TEXT("Уйти")));
    GetWidgetFromName(TEXT("Job"))->SetVisibility(Available || Ready ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    const bool Smith=NPC->Service==EKapsTownService::Smith || NPC->Service==EKapsTownService::SwordSmith;
    const bool Trainer=NPC->Service==EKapsTownService::AttackTrainer || NPC->Service==EKapsTownService::HealthTrainer;
    Set(TEXT("TradeCaption"),FText::FromString(Smith ? TEXT("К оружию") : TEXT("Обучение")));
    GetWidgetFromName(TEXT("Trade"))->SetVisibility(Smith || Trainer ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UKapsDemoWidget::DialogueJob()
{
    auto* NPC=Speaker.Get();
    if (!NPC || !NPC->bOffersJob) return;
    auto* Quests=GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>();
    const auto Info=Quests->GetJob(NPC->Job.Id);
    if (Info.Stage==EKapsJobStage::Ready && Quests->ClaimJob(NPC->Job.Id))
        GetWorld()->GetSubsystem<UKapsDemoFlow>()->NotifyPickup(FText::Format(FText::FromString(TEXT("За работу получено {0} серебра")),FText::AsNumber(Info.Silver)),TEXT("Silver"));
    else if (Info.Stage==EKapsJobStage::Unaccepted) Quests->AcceptJob(NPC->Job);
    RefreshDialogue();
}

void UKapsDemoWidget::DialogueTrade()
{
    auto* NPC=Speaker.Get();
    if (!NPC) return;
    auto* Flow=GetWorld()->GetSubsystem<UKapsDemoFlow>();
    Flow->CloseItemPanel();
    Flow->OpenItemPanel(NPC->Service==EKapsTownService::Smith || NPC->Service==EKapsTownService::SwordSmith ? TEXT("Smith") : TEXT("Trainer"),NPC->Price);
}

