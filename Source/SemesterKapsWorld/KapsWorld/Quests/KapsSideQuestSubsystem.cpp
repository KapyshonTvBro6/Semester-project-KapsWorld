#include "KapsSideQuestSubsystem.h"
#include "Engine/World.h"
#include "KapsWorld/UI/KapsDemoFlow.h"

#define LOCTEXT_NAMESPACE "KapsSideQuest"

FText UKapsSideQuestSubsystem::GetGuildDialogue() const
{
	switch (Stage)
	{
	case EKapsSideQuestStage::Accepted:
		return LOCTEXT("Reminder", "Разведчика видели у бокового прохода. Ищи медный жетон со знаком гильдии.");
	case EKapsSideQuestStage::TokenFound:
		return LOCTEXT("TokenFound", "У тебя жетон? Дай взглянуть. Да, это он.");
	case EKapsSideQuestStage::Completed:
		return LOCTEXT("AfterTurnIn", "Рекомендация уже у тебя. Если спросят, скажи, что за тебя поручилась гильдия.");
	default:
		return LOCTEXT("Offer", "Наш разведчик не вернулся из подземелья. Если найдёшь его жетон, принеси мне.");
	}
}

FText UKapsSideQuestSubsystem::GetTurnInReply() const
{
	return LOCTEXT("TurnIn", "Спасибо, что вернул жетон. Возьми рекомендацию. Я расскажу о твоём поступке.");
}

FText UKapsSideQuestSubsystem::GetElixirEpilogue() const
{
	if (HasGuildRecommendation())
	{
		return LOCTEXT("CountEnding", "Ты принёс эликсир домой, и мать выздоровела.\nГильдия рассказала о твоих поступках при дворе. Корона пожаловала тебе титул графа.");
	}

	return LOCTEXT("FamilyEnding", "Ты принёс эликсир домой. Мать выпила его и вскоре выздоровела.");
}

bool UKapsSideQuestSubsystem::TryAccept()
{
	return TryAdvance(EKapsSideQuestStage::Available, EKapsSideQuestStage::Accepted);
}

bool UKapsSideQuestSubsystem::TryCollectToken()
{
	return TryAdvance(EKapsSideQuestStage::Accepted, EKapsSideQuestStage::TokenFound);
}

bool UKapsSideQuestSubsystem::TryTurnIn()
{
	return TryAdvance(EKapsSideQuestStage::TokenFound, EKapsSideQuestStage::Completed);
}

void UKapsSideQuestSubsystem::RestoreStage(EKapsSideQuestStage SavedStage)
{
	if (Stage != SavedStage)
	{
		Stage = SavedStage;
		++JobRevision;
		OnStageChanged.Broadcast(Stage);
	}
}

void UKapsSideQuestSubsystem::ResetForNewRun()
{
    RestoreJobs({},0);
	RestoreStage(EKapsSideQuestStage::Available);
}

bool UKapsSideQuestSubsystem::TryAdvance(EKapsSideQuestStage Expected, EKapsSideQuestStage Next)
{
	if (Stage != Expected)
	{
		return false;
	}

	RestoreStage(Next);
    if (GetWorld())
        if (auto* Flow = GetWorld()->GetSubsystem<UKapsDemoFlow>())
            Flow->NotifyPickup(Next == EKapsSideQuestStage::Completed ? LOCTEXT("GuildReward", "Получена рекомендация гильдии") :
                Next == EKapsSideQuestStage::TokenFound ? LOCTEXT("GuildTokenNotice", "Получен жетон разведчика") :
                    LOCTEXT("GuildAcceptedNotice", "Поручение гильдии принято"), TEXT("Quest"));
	return true;
}

#undef LOCTEXT_NAMESPACE
