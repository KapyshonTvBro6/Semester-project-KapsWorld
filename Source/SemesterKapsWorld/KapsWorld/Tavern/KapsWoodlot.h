#pragma once
#include "KapsWorld/Tavern/KapsTavernStation.h"
#include "KapsWoodlot.generated.h"

class UAnimMontage;

UCLASS(Blueprintable)
class SEMESTERKAPSWORLD_API AKapsWoodlot : public AKapsTavernStation
{
    GENERATED_BODY()
public:
    AKapsWoodlot();
    virtual void Tick(float Dt) override;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Woodcutting") FName Mission = TEXT("ForgeFirewood");
    UPROPERTY(EditInstanceOnly,BlueprintReadWrite,Category="Woodcutting") FName TreeId = TEXT("TownTree01");
    UPROPERTY(EditInstanceOnly,BlueprintReadWrite,Category="Woodcutting") bool bDeliveryStation = false;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Woodcutting", meta=(ClampMin="1")) int32 Presses = 4;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Woodcutting", meta=(ClampMin="0.1")) float SecondsPerKey = 2.f;
    UFUNCTION(BlueprintImplementableEvent,Category="Woodcutting") void OnChop(int32 Count, bool bFinished);
protected:
    virtual void BeginPlay() override;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Woodcutting") TObjectPtr<UStaticMesh> FelledMesh;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Woodcutting") TObjectPtr<UStaticMesh> SplitMesh;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Woodcutting") TObjectPtr<UAnimMontage> ChopMontage;
    virtual FText GetInteractionPrompt() const override;
    virtual bool UseStation(ACharacter* Player, FText& Result) override;
private:
    int32 Step=INDEX_NONE;
    double Deadline=0;
    uint64 BeganFrame=0;
    FKey Required;
    bool bHolding = false;
    double HoldStarted = -1;
    int32 ShownTenths = INDEX_NONE;
    void NextKey(bool bHold);
    void RefreshTree();
    void Finish(bool bSuccess);
};

