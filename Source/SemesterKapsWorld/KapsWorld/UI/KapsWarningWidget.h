#pragma once
#include "Blueprint/UserWidget.h"
#include "KapsWarningWidget.generated.h"

class UImage;
class UTextBlock;

UCLASS()
class SEMESTERKAPSWORLD_API UKapsWarningWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void UpdateVitals(float HealthFraction, float Satiety, float Fatigue);
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Warnings") FVector HealthThresholds = FVector(.25,.15,.05);
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Warnings") float SatietyThreshold = 25.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Warnings") float SleepThreshold = 75.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Warnings", meta=(ClampMin="0.1")) float ReadSeconds = 6.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Warnings", meta=(ClampMin="0.01")) float SlideSeconds = .28f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Warnings") float PulseFrequency = .8f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Warnings") TArray<FText> HealthMessages;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Warnings") FText HungerMessage;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Warnings") FText TiredMessage;
    UKapsWarningWidget(const FObjectInitializer& Init);
protected:
    virtual void NativeTick(const FGeometry& Geometry,float DeltaSeconds) override;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UWidget> Banner;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> HealthIcon;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> HungerIcon;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> TiredIcon;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> BloodEdges;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> TiredEdges;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> WarningText;
private:
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UWidget> HungerBanner;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> HungerText;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UWidget> TiredBanner;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> TiredText;
    int32 Severity = 0;
    bool bHungry = false, bTired = false;
    float HealthAge = -1.f, HungerAge = -1.f, TiredAge = -1.f;
    float BloodOpacity = 0, PulsePhase = 0;
    void TickBanner(UWidget* Widget, float& Age, float DeltaSeconds, int32& VisibleCount);
};

