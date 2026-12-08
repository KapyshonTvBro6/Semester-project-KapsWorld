#include "KapsWorld/UI/KapsWarningWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

UKapsWarningWidget::UKapsWarningWidget(const FObjectInitializer& Init) : Super(Init)
{
    HealthMessages = {FText::FromString(TEXT("Мало здоровья. Восстановите HP.")),
        FText::FromString(TEXT("ЗДОРОВЬЕ НА ИСХОДЕ. ОТСТУПИТЕ!")),
        FText::FromString(TEXT("КРИТИЧЕСКОЕ ЗДОРОВЬЕ! ОТСТУПИТЕ И ВОССТАНОВИТЕ HP."))};
    HungerMessage = FText::FromString(TEXT("Вы голодны. Вернитесь в таверну и поешьте."));
    TiredMessage = FText::FromString(TEXT("Вы устали. Пора поспать в таверне."));
}

void UKapsWarningWidget::UpdateVitals(float Hp, float Food, float Fatigue)
{
    if (!Banner || !TiredEdges || !BloodEdges) return;
    const int32 Next = Hp < HealthThresholds.Z ? 3 : Hp < HealthThresholds.Y ? 2 : Hp < HealthThresholds.X ? 1 : 0;
    if (Next != Severity)
    {
        Pending.RemoveAll([](int32 Id){ return Id <= 3; });
        if (Current > 0 && Current <= 3) Current = 0;
        if (Next > Severity)
        {
            // A worsening injury takes precedence over needs, which remain queued.
            if (Current >= 4) Pending.AddUnique(Current);
            Current = 0;
            Pending.Insert(Next,0);
        }
        Severity = Next;
    }
    auto UpdateNeed = [this](int32 Id, bool Active, bool& Previous)
    {
        if (Active && !Previous) Pending.AddUnique(Id);
        if (!Active)
        {
            Pending.Remove(Id);
            if (Current == Id) Current = 0;
        }
        Previous = Active;
    };
    UpdateNeed(4,Food < SatietyThreshold,bHungry);
    UpdateNeed(5,Fatigue >= SleepThreshold,bTired);
    BloodOpacity = Next ? .22f + .5f * (1.f - FMath::Clamp(Hp / FMath::Max(.001,HealthThresholds.X),0.,1.)) : 0.f;
    if (!Next) BloodEdges->SetRenderOpacity(0.f);
    TiredEdges->SetRenderOpacity(.57f * FMath::GetMappedRangeValueClamped(FVector2D(SleepThreshold,100),FVector2D(0,1),Fatigue));
    if (!Current) BeginNext();
}

void UKapsWarningWidget::BeginNext()
{
    if (Pending.IsEmpty())
    {
        Current=0;
        Banner->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }
    Current=Pending[0]; Pending.RemoveAt(0); Age=0;
    const auto Vis = [](bool Show){ return Show ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed; };
    HealthIcon->SetVisibility(Vis(Current <= 3)); HungerIcon->SetVisibility(Vis(Current == 4)); TiredIcon->SetVisibility(Vis(Current == 5));
    const FText Message = Current == 4 ? HungerMessage : Current == 5 ? TiredMessage :
        HealthMessages.IsValidIndex(Current-1) ? HealthMessages[Current-1] : FText::GetEmpty();
    WarningText->SetText(Current == 2 ? Message.ToUpper() : Message);
    WarningText->SetColorAndOpacity(Current == 3 ? FLinearColor(1,.15,.12) : FLinearColor::White);
    Banner->SetVisibility(ESlateVisibility::HitTestInvisible);
    Banner->SetRenderTranslation({0,-150});
}

void UKapsWarningWidget::NativeTick(const FGeometry& Geometry,float Dt)
{
    Super::NativeTick(Geometry,Dt);
    if (BloodEdges && BloodOpacity > 0)
    {
        PulsePhase=FMath::Fmod(PulsePhase + Dt*FMath::Max(0.f,PulseFrequency),1.f);
        BloodEdges->SetRenderOpacity(BloodOpacity*(.78f+.22f*FMath::Cos(2.f*PI*PulsePhase)));
    }
    if (!Current) return;
    Age+=Dt;
    const float Slide=FMath::Max(.01f,SlideSeconds);
    const float HideAt=Slide+FMath::Max(.1f,ReadSeconds);
    if (Age >= HideAt+Slide) {BeginNext();return;}
    const float Outside=Age < Slide ? 1.f-Age/Slide : FMath::Max(0.f,(Age-HideAt)/Slide);
    Banner->SetRenderTranslation({0,-150.f*Outside});
}

