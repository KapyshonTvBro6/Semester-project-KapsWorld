#include "KapsWorld/UI/KapsDemoFlow.h"
#include "KapsWorld/Tavern/KapsTavernStation.h"
#include "KapsWorld/Tavern/KapsWoodlot.h"
#include "KapsWorld/Quests/KapsSideQuestSubsystem.h"
#include "KapsWorld/Dungeon/KapsDungeonDaySubsystem.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"

void UKapsDemoFlow::ShowChallenge(AActor* Source,const FText& Text)
{
    if (!Overlay || Screen != EKapsDemoScreen::Playing || (Text.IsEmpty() && ChallengeOwner.Get()!=Source)) return;
    ChallengeOwner = Text.IsEmpty() ? nullptr : Source;
    if (auto* Label=Cast<UTextBlock>(Overlay->GetWidgetFromName(TEXT("ChallengeText")))) Label->SetText(Text);
}

bool UKapsDemoFlow::IsWoodcutting() const
{
    return Cast<AKapsWoodlot>(ChallengeOwner.Get()) != nullptr;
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
    if (auto* Potion = Cast<UButton>(GetWidgetFromName(TEXT("Potion"))))
        Potion->OnClicked.AddUniqueDynamic(this, &UKapsDemoWidget::DialoguePotion);
    if (auto* Offers = Cast<UComboBoxString>(GetWidgetFromName(TEXT("Offers"))))
        Offers->OnSelectionChanged.AddUniqueDynamic(this, &UKapsDemoWidget::DialogueOfferChanged);
    RefreshDialogue();
}

void UKapsDemoWidget::RefreshDialogue()
{
    auto* NPC=Speaker.Get();
    if (!NPC) { PanelClose();return; }
    auto* Quests=GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>();
    if (NPC->Service == EKapsTownService::Guild)
    {
        const auto Stage = Quests->GetStage();
        CastChecked<UTextBlock>(GetWidgetFromName(TEXT("Title")))->SetText(NPC->Speaker);
        CastChecked<UTextBlock>(GetWidgetFromName(TEXT("Speech")))->SetText(Quests->GetGuildDialogue());
        CastChecked<UTextBlock>(GetWidgetFromName(TEXT("JobCaption")))->SetText(FText::FromString(
            Stage == EKapsSideQuestStage::TokenFound ? TEXT("Вернуть жетон") : TEXT("Принять")));
        GetWidgetFromName(TEXT("Job"))->SetVisibility(Stage == EKapsSideQuestStage::Available ||
            Stage == EKapsSideQuestStage::TokenFound ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        GetWidgetFromName(TEXT("Trade"))->SetVisibility(ESlateVisibility::Collapsed);
        if (auto* Potion = GetWidgetFromName(TEXT("Potion"))) Potion->SetVisibility(ESlateVisibility::Collapsed);
        if (auto* Offers = GetWidgetFromName(TEXT("Offers"))) Offers->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }
    const bool Trainer = NPC->Service == EKapsTownService::AttackTrainer || NPC->Service == EKapsTownService::HealthTrainer;
    const bool Smith = NPC->Service == EKapsTownService::Smith || NPC->Service == EKapsTownService::SwordSmith;
    DialogueJobs.Reset();
    if (!NPC->JobPool.IsEmpty()) DialogueJobs = Quests->GetJobOffers(NPC->JobPool, NPC->MaxJobOffers);
    else if (NPC->bOffersJob)
    {
        FKapsJob Job = NPC->Job;
        if (Job.Title.IsEmpty()) Job.Title = FText::FromString(TEXT("Дрова для кузнеца"));
        if (Job.Objective.IsEmpty()) Job.Objective = NPC->Reminder;
        Quests->PrepareJob(Job);
        DialogueJobs.Add(Job);
    }

    int32 SelectedIndex = DialogueJobs.IndexOfByPredicate([this](const FKapsJob& Job) { return Job.Id == SelectedJobId; });
    if (SelectedIndex == INDEX_NONE && !DialogueJobs.IsEmpty()) SelectedIndex = 0;
    const FKapsJob* Selection = DialogueJobs.IsValidIndex(SelectedIndex) ? &DialogueJobs[SelectedIndex] : nullptr;
    SelectedJobId = Selection ? Selection->Id : NAME_None;
    const auto Info = Quests->GetJob(SelectedJobId);
    const bool Available = Selection && Quests->IsJobAvailable(SelectedJobId);
    const bool Ready = Info.Stage == EKapsJobStage::Ready;
    const bool Active = Info.Stage == EKapsJobStage::Active;
    if (auto* Offers = Cast<UComboBoxString>(GetWidgetFromName(TEXT("Offers"))))
    {
        const TGuardValue<bool> UpdateGuard(bUpdatingOffers, true);
        Offers->ClearOptions();
        for (const auto& Job : DialogueJobs)
        {
            FString Name = Job.Title.IsEmpty() ? Job.Id.ToString() : Job.Title.ToString();
            if (Offers->FindOptionIndex(Name) != INDEX_NONE) Name += TEXT(" (") + Job.Id.ToString() + TEXT(")");
            Offers->AddOption(Name);
        }
        if (SelectedIndex != INDEX_NONE) Offers->SetSelectedIndex(SelectedIndex);
        Offers->SetVisibility(bViewingMission && DialogueJobs.Num() > 1 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
    auto Set=[this](FName Name,const FText& Text){ CastChecked<UTextBlock>(GetWidgetFromName(Name))->SetText(Text); };
    Set(TEXT("Title"),NPC->Speaker);
    const int32 Day = GetGameInstance()->GetSubsystem<UKapsDungeonDaySubsystem>()->GetDay();
    const FText* DailyLine = NPC->DailyGreetings.Find(Day);
    FText Line = DailyLine ? *DailyLine : NPC->Greeting;
    if (!bViewingMission && Smith && !DailyLine)
        Line=FText::FromString(TEXT("Привет! Хочешь купить или продать оружие?"));
    else if (Trainer)
    {
        const FText Offer = FText::Format(FText::FromString(TEXT("Могу тебя обучить или продать лечебное зелье за {0} серебра.")), FText::AsNumber(NPC->PotionPrice));
        Line = DailyLine ? FText::Format(FText::FromString(TEXT("{0}\n{1}")), *DailyLine, Offer) : Offer;
    }
    else if (!bViewingMission && Selection && !NPC->JobPool.IsEmpty())
        Line = NPC->Greeting;
    else if (Ready && !Quests->CanReturnJobTool(SelectedJobId))
        Line = FText::FromString(TEXT("Верни мой топор, пожалуйста. Экипируй меч, чтобы закончить поручение."));
    else if (Available || Ready) Line=FText::Format(FText::FromString(TEXT("{0}\nНаграда: {1} серебра.")),Ready ? NPC->Thanks : (Selection->Objective.IsEmpty() ? Line : Selection->Objective),FText::AsNumber(Info.Silver));
    else if (Info.Stage==EKapsJobStage::Active) Line=FText::Format(FText::FromString(TEXT("{0}\nГотово: {1} / {2}.")),NPC->Reminder,FText::AsNumber(Info.Progress),FText::AsNumber(Info.Goal));
    else if (Info.Stage==EKapsJobStage::Paid) Line=NPC->Thanks;
    else if (NPC->bOffersJob) Line=FText::FromString(TEXT("Сегодня работы нет. Загляни позже."));
    Set(TEXT("Speech"),Line);
    Set(TEXT("JobCaption"),FText::FromString(!bViewingMission ? TEXT("Миссия") : Ready ? TEXT("Сдать задание") : TEXT("Принять")));
    Set(TEXT("CloseCaption"),FText::FromString(bViewingMission && Available ? TEXT("Отказаться") : TEXT("Закрыть")));
    GetWidgetFromName(TEXT("Job"))->SetVisibility(Available || Ready || (Active && !bViewingMission) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    Set(TEXT("TradeCaption"),FText::FromString(Smith ? TEXT("Магазин") : TEXT("Улучшения")));
    GetWidgetFromName(TEXT("Trade"))->SetVisibility(Smith || Trainer ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (auto* Potion = GetWidgetFromName(TEXT("Potion")))
        Potion->SetVisibility(Trainer ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UKapsDemoWidget::DialogueJob()
{
    auto* NPC=Speaker.Get();
    if (!NPC) return;
    auto* Quests=GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>();
    if (NPC->Service == EKapsTownService::Guild)
    {
        if (!Quests->TryAccept()) Quests->TryTurnIn();
        RefreshDialogue();
        return;
    }
    if (DialogueJobs.IsEmpty()) return;
    if (!bViewingMission)
    {
        bViewingMission = true;
        RefreshDialogue();
        return;
    }
    const FKapsJob* Job = DialogueJobs.FindByPredicate([this](const FKapsJob& Offer) { return Offer.Id == SelectedJobId; });
    if (!Job) return;
    const auto Info = Quests->GetJob(Job->Id);
    if (Info.Stage==EKapsJobStage::Ready && Quests->ClaimJob(Job->Id))
        GetWorld()->GetSubsystem<UKapsDemoFlow>()->NotifyPickup(FText::Format(FText::FromString(TEXT("За работу получено {0} серебра")),FText::AsNumber(Info.Silver)),TEXT("Silver"));
    else if (Info.Stage==EKapsJobStage::Unaccepted) Quests->AcceptJobFrom(*Job, NPC->Speaker);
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


void UKapsDemoWidget::DialogueOfferChanged(FString Selected, ESelectInfo::Type Reason)
{
    if (bUpdatingOffers) return;
    const auto* Options = Cast<UComboBoxString>(GetWidgetFromName(TEXT("Offers")));
    const int32 Index = Options ? Options->GetSelectedIndex() : INDEX_NONE;
    if (!DialogueJobs.IsValidIndex(Index)) return;
    SelectedJobId = DialogueJobs[Index].Id;
    RefreshDialogue();
}

void UKapsDemoWidget::DialoguePotion()
{
    const auto* NPC = Speaker.Get();
    if (!NPC || (NPC->Service != EKapsTownService::AttackTrainer && NPC->Service != EKapsTownService::HealthTrainer)) return;
    auto* Loot = GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
    const bool Bought = Loot->BuyPotion(NPC->PotionPrice);
    if (auto* Flow = GetWorld()->GetSubsystem<UKapsDemoFlow>(); Bought && Flow) Flow->RefreshPlayerHUD();
    if (auto* Speech = Cast<UTextBlock>(GetWidgetFromName(TEXT("Speech"))))
    {
        Speech->SetText(FText::Format(FText::FromString(Bought ?
            TEXT("Зелье куплено. В сумке: {0}. Серебро: {1}.") :
            TEXT("Не удалось купить зелье. Цена: {2}. Серебро: {1}.")),
            FText::AsNumber(Loot->GetPotionCount()), FText::AsNumber(Loot->GetSilver()), FText::AsNumber(NPC->PotionPrice)));
    }
}

void UKapsDemoWidget::RefreshQuestTracker()
{
    auto* List = Cast<UScrollBox>(GetWidgetFromName(TEXT("QuestList")));
    if (!List) return;
    const auto* Quests = GetGameInstance()->GetSubsystem<UKapsSideQuestSubsystem>();
    const int32 Revision = Quests->GetJobRevision();
    if (DisplayedJobRevision == Revision) return;
    DisplayedJobRevision = Revision;
    List->ClearChildren();

    TArray<FName> Active;
    for (const auto& Entry : Quests->GetJobs())
        if (Entry.Value.Stage == EKapsJobStage::Active || Entry.Value.Stage == EKapsJobStage::Ready)
            Active.Add(Entry.Key);
    const auto GuildStage = Quests->GetStage();
    const bool GuildReady = GuildStage == EKapsSideQuestStage::TokenFound;
    const bool GuildActive = GuildReady || GuildStage == EKapsSideQuestStage::Accepted;
    List->SetVisibility(Active.IsEmpty() && !GuildActive ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    Active.Sort(FNameLexicalLess());
    if (Active.IsEmpty() && !GuildActive) return;

    auto* CardClass = LoadClass<UUserWidget>(nullptr,TEXT("/Game/KapsWorld/UI/WBP_QuestCard.WBP_QuestCard_C"));
    if (!CardClass) return;
    auto AddCard = [this, List, CardClass](const FText& Giver, const FText& Objective, int32 Progress, int32 Goal, bool Ready)
    {
        auto* Card = CreateWidget<UUserWidget>(GetOwningPlayer(), CardClass);
        if (!Card) return;
        auto Text = [Card](FName Name, const FText& Value)
        {
            if (auto* Label = Cast<UTextBlock>(Card->GetWidgetFromName(Name))) Label->SetText(Value);
        };
        Text(TEXT("QuestGiver"), Giver);
        Text(TEXT("QuestObjective"), Objective);
        Text(TEXT("QuestProgress"), FText::Format(FText::FromString(Ready ?
            TEXT("{0} / {1} · можно сдать") : TEXT("{0} / {1}")), FText::AsNumber(Progress), FText::AsNumber(Goal)));
        if (UScrollBoxSlot* CardSlot = Cast<UScrollBoxSlot>(List->AddChild(Card)))
        {
            CardSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
        }
    };
    for (const FName Id : Active)
    {
        const auto Info = Quests->GetJob(Id);
        const bool Firewood = Id == TEXT("ForgeFirewood");
        AddCard(Info.Giver.IsEmpty() ? FText::FromString(Firewood ? TEXT("Кузнец") : TEXT("Поручение")) : Info.Giver,
            Info.Objective.IsEmpty() && Firewood ? FText::FromString(TEXT("Заготовь дрова")) : Info.Objective,
            Info.Progress, Info.Goal, Info.Stage == EKapsJobStage::Ready);
    }
    if (GuildActive)
    {
        AddCard(FText::FromString(TEXT("Гильдия")), FText::FromString(GuildReady ?
            TEXT("Верни жетон разведчика в гильдию.") : TEXT("Найди жетон разведчика у бокового прохода.")),
            GuildReady ? 1 : 0, 1, GuildReady);
    }
}
