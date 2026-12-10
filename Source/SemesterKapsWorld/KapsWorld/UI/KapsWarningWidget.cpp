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
    if (Next > Severity)
    {
        HealthAge = 0.f;
        const FText Message = HealthMessages.IsValidIndex(Next - 1) ? HealthMessages[Next - 1] : FText::GetEmpty();
        WarningText->SetText(Next == 2 ? Message.ToUpper() : Message);
        WarningText->SetColorAndOpacity(Next == 3 ? FLinearColor(1.f,.15f,.12f) : FLinearColor::White);
    }
    else if (Next < Severity) HealthAge = -1.f;
    Severity = Next;

    const bool Hungry = Food < SatietyThreshold;
    const bool Tired = Fatigue >= SleepThreshold;
    if (Hungry != bHungry)
    {
        HungerAge = Hungry ? 0.f : -1.f;
        if (HungerText) HungerText->SetText(HungerMessage);
    }
    if (Tired != bTired)
    {
        TiredAge = Tired ? 0.f : -1.f;
        if (TiredText) TiredText->SetText(TiredMessage);
    }
    bHungry = Hungry;
    bTired = Tired;

    BloodOpacity = Next ? .22f + .5f * (1.f - FMath::Clamp(Hp / FMath::Max(.001,HealthThresholds.X),0.,1.)) : 0.f;
    if (!Next) BloodEdges->SetRenderOpacity(0.f);
    TiredEdges->SetRenderOpacity(.57f * FMath::GetMappedRangeValueClamped(FVector2D(SleepThreshold,100),FVector2D(0,1),Fatigue));
}

void UKapsWarningWidget::TickBanner(UWidget* Widget, float& Age, float DeltaSeconds, int32& VisibleCount)
{
    if (!Widget) return;
    if (Age >= 0.f) Age += DeltaSeconds;
    const float Slide = FMath::Max(.01f, SlideSeconds);
    const float HideAt = Slide + FMath::Max(.1f, ReadSeconds);
    if (Age < 0.f || Age >= HideAt + Slide)
    {
        Age = -1.f;
        Widget->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    const float VisibleFraction = FMath::Min(FMath::Clamp(Age / Slide, 0.f, 1.f),
        1.f - FMath::Clamp((Age - HideAt) / Slide, 0.f, 1.f));
    const float Y = VisibleCount++ * 139.f;
    Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
    Widget->SetRenderTranslation({0.f, Y - 20.f * (1.f - VisibleFraction)});
    Widget->SetRenderOpacity(VisibleFraction);
}

void UKapsWarningWidget::NativeTick(const FGeometry& Geometry, float Dt)
{
    Super::NativeTick(Geometry, Dt);
    if (BloodEdges && BloodOpacity > 0)
    {
        PulsePhase = FMath::Fmod(PulsePhase + Dt * FMath::Max(0.f, PulseFrequency), 1.f);
        BloodEdges->SetRenderOpacity(BloodOpacity * (.78f + .22f * FMath::Cos(2.f * PI * PulsePhase)));
    }

    int32 VisibleCount = 0;
    TickBanner(Banner, HealthAge, Dt, VisibleCount);
    TickBanner(HungerBanner, HungerAge, Dt, VisibleCount);
    TickBanner(TiredBanner, TiredAge, Dt, VisibleCount);
}
