#pragma once
#include "KapsWorld/Tavern/KapsTavernStation.h"
#include "KapsWoodlot.generated.h"

UCLASS(Blueprintable)
class SEMESTERKAPSWORLD_API AKapsWoodlot : public AKapsTavernStation
{
    GENERATED_BODY()
public:
    AKapsWoodlot();
    virtual void Tick(float Dt) override;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Woodcutting") FName Mission = TEXT("ForgeFirewood");
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Woodcutting", meta=(ClampMin="1")) int32 Presses = 4;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Woodcutting", meta=(ClampMin="0.1")) float SecondsPerKey = 2.f;
    UFUNCTION(BlueprintImplementableEvent,Category="Woodcutting") void OnChop(int32 Count, bool bFinished);
protected:
    virtual void BeginPlay() override;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Woodcutting") TObjectPtr<UStaticMesh> FelledMesh;
    virtual FText GetInteractionPrompt() const override;
    virtual bool UseStation(ACharacter* Player, FText& Result) override;
private:
    int32 Step=INDEX_NONE;
    double Deadline=0;
    uint64 BeganFrame=0;
    FKey Required;
    void NextKey();
    void Finish(bool bSuccess);
};

