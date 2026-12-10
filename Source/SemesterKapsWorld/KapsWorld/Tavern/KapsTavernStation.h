#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KapsWorld/Quests/KapsTownJob.h"
#include "KapsTavernStation.generated.h"

class ACharacter;
class USceneComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UWidgetComponent;

UCLASS(Abstract, Blueprintable)
class SEMESTERKAPSWORLD_API AKapsTavernStation : public AActor
{
	GENERATED_BODY()

public:
	AKapsTavernStation();
	virtual void Tick(float DeltaSeconds) override;

	/** Also usable from the town's Blueprint interaction handler. */
	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Tavern")
	bool TryInteract(ACharacter* Player);

protected:
	virtual void BeginPlay() override;
	virtual FText GetWorldLabel() const { return FText::GetEmpty(); }
	virtual FText GetInteractionPrompt() const;
	virtual bool UseStation(ACharacter* Player, FText& Result);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tavern", meta = (ClampMin = "1.0", Units = "cm"))
	float InteractionRadius = 160.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tavern")
	bool bHandleKeyboardInput = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tavern")
	TObjectPtr<UStaticMeshComponent> Visual;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tavern")
	TObjectPtr<UTextRenderComponent> Prompt;

private:
	UPROPERTY(Transient) TObjectPtr<UWidgetComponent> Nameplate;
	bool IsPlayerInRange(const ACharacter* Player) const;
	FText Feedback;
	double FeedbackUntil = 0.0;
	uint64 LastInteractionFrame = MAX_uint64;
	bool bInteractionInProgress = false;
};

UCLASS(Blueprintable)
class SEMESTERKAPSWORLD_API AKapsTavernMeal : public AKapsTavernStation
{
	GENERATED_BODY()

public:
	AKapsTavernMeal();

protected:
	virtual FText GetInteractionPrompt() const override;
	virtual bool UseStation(ACharacter* Player, FText& Result) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tavern", meta = (ClampMin = "1"))
	int32 SilverPrice = 5;
};

UCLASS(Blueprintable)
class SEMESTERKAPSWORLD_API AKapsTavernBed : public AKapsTavernStation
{
	GENERATED_BODY()

public:
	AKapsTavernBed();

protected:
	virtual FText GetInteractionPrompt() const override;
	virtual bool UseStation(ACharacter* Player, FText& Result) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tavern")
	TObjectPtr<USceneComponent> RespawnPoint;
};

UENUM(BlueprintType)
enum class EKapsTownService : uint8 { Smith, AttackTrainer, HealthTrainer, TownPassage, DungeonPassage, Apothecary, SwordSmith, DepthPassage, Resident, Guild };

UCLASS(Blueprintable)
class SEMESTERKAPSWORLD_API AKapsTownService : public AKapsTavernStation
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue") bool bUseDialogue = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue") FText Speaker = FText::FromString(TEXT("Кузнец"));
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue", meta=(MultiLine=true)) FText Greeting = FText::FromString(TEXT("Горн остывает. Поможешь заготовить дрова?"));
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue") FText Reminder = FText::FromString(TEXT("Экипируй топор в инвентаре и подойди к дереву на лесорубке."));
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue") FText Thanks = FText::FromString(TEXT("Хорошие дрова. Теперь горн протянет до утра."));
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue") TMap<int32, FText> DailyGreetings;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue") bool bOffersJob = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue", meta=(EditCondition="bOffersJob")) FKapsJob Job;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
    TArray<FKapsJob> JobPool;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue", meta=(ClampMin="1"))
    int32 MaxJobOffers = 4;
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Service", meta=(ClampMin="1"))
    int32 PotionPrice = 8;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Service")
    EKapsTownService Service = EKapsTownService::Smith;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Service", meta=(ClampMin="1"))
    int32 Price = 10;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Service") FName SwordId = TEXT("IronSword");
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Passage") FName DestinationMap;
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Passage") FName RequiredBossId;
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Passage") FText DestinationLabel;
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Passage") FName DestinationArrivalTag;
protected:
    virtual FText GetWorldLabel() const override;
    virtual FText GetInteractionPrompt() const override;
    virtual bool UseStation(ACharacter* Player, FText& Result) override;
};
