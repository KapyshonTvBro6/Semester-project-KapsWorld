#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/GameModeBase.h"
#include "TimerManager.h"
#include "KapsWorld/Quests/KapsTownJob.h"
#include "KapsDemoFlow.generated.h"

class UTextBlock;
class UProgressBar;
class UPointLightComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

UENUM()
enum class EKapsDemoScreen : uint8 { Menu, Playing, Pause, Victory, Death };

UCLASS()
class SEMESTERKAPSWORLD_API AKapsMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AKapsMenuGameMode();
};

UCLASS()
class SEMESTERKAPSWORLD_API AKapsDemoExit : public AActor
{
	GENERATED_BODY()
public:
	AKapsDemoExit();
	void UpdateProximity(float Distance);
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Label;
};

UCLASS()
class SEMESTERKAPSWORLD_API UKapsDemoFlow : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	void ShowScreen(EKapsDemoScreen NewScreen);
	void Play();
	bool Continue();
	void Menu();
	void Quit();
	void Resume();
	void RefreshPlayerHUD();
	void ShowHit(float Damage);
	void ShowAttackCooldown(float RemainingSeconds);
	void ShowAttackNeeds(float Cost);
	void ClearAttackFeedback();
	UFUNCTION(BlueprintCallable, Category="Equipment") void SelectBow();
    bool OpenItemPanel(FName Kind, int32 Price = 0);
    bool OpenDialogue(class AKapsTownService* NPC);
    void ShowChallenge(AActor* Source,const FText& Text);
    bool IsWoodcutting() const;
    void CloseItemPanel();
    bool HasItemPanel() const { return ItemPanel != nullptr; }
    void NotifyPickup(const FText& Message, FName Icon = TEXT("Backpack"));
	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Ending")
	bool TryFinishWithElixir();

	const FText& GetElixirEpilogue() const { return ElixirEpilogue; }
	UFUNCTION() void PlayerDied();
	EKapsDemoScreen Screen = EKapsDemoScreen::Playing;
	float Health = 100.0f;
	float MaxHealth = 100.0f;
	bool bNearExit = false;
	bool bLegacyDungeon = false;
	FString WeaponHints;
    FString BowHint;
    FString PotionHint;
private:
	UPROPERTY() TObjectPtr<class UKapsDemoWidget> Overlay;
	UPROPERTY() TObjectPtr<AKapsDemoExit> Exit;
	UPROPERTY() TObjectPtr<UActorComponent> HealthSource;
	FText ElixirEpilogue;
	bool bReady = false;
    TWeakObjectPtr<AActor> ChallengeOwner;
    UPROPERTY() TObjectPtr<UKapsDemoWidget> ItemPanel;
	float RecoveryElapsed = 0;
	float ElapsedSinceSample = 0.25f;
	float AttackReadyAt = 0.0f;
	float RejectedAttackCost = 0.0f;
	FTimerHandle HitFeedbackTimer;
	FTimerHandle AttackFeedbackTimer;
	UFUNCTION() void OnNeedsChanged();
	void RefreshAttackCooldown();
	void CreateExit();
	void ReadPlayerState();
};

UCLASS()
class SEMESTERKAPSWORLD_API UKapsDemoWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	void Build();
	void SetStatusFill(FName ImageName, float Fraction);
	void RefreshVitals();
	void RefreshNeeds();
	void SetAttackFeedback(const FText& Message);
	void ShowPickup(const FText& Message, FName Icon);
    void BuildItemPanel(FName Kind, int32 Price);
    void BuildDialogue(class AKapsTownService* NPC);
    UFUNCTION() void DialogueJob();
    UFUNCTION() void DialogueTrade();
    UFUNCTION() void DialoguePotion();
    UFUNCTION() void DialogueOfferChanged(FString Selected, ESelectInfo::Type Reason);
    void RefreshDialogue();
    TWeakObjectPtr<class AKapsTownService> Speaker;
    bool bViewingMission = false;
    bool bUpdatingOffers = false;
    FName SelectedJobId;
    TArray<FKapsJob> DialogueJobs;
    void RefreshQuestTracker();
    int32 DisplayedJobRevision = INDEX_NONE;
    UFUNCTION() void PanelPrimary();
    UFUNCTION() void PanelSell();
    UFUNCTION() void PanelClose();
    UFUNCTION() void PanelSelection(FString Selected, ESelectInfo::Type Reason);
	UFUNCTION() void PlayClicked();
	UFUNCTION() void ContinueClicked();
	UFUNCTION() void MenuClicked();
	UFUNCTION() void QuitClicked();
	UFUNCTION() void ResumeClicked();
	UFUNCTION() void MusicVolumeChanged(float Value);
private:
	UPROPERTY() TObjectPtr<UTextBlock> HealthLabel;
	UPROPERTY() TObjectPtr<UTextBlock> ProgressLabel;
	UPROPERTY() TObjectPtr<UTextBlock> Controls;
	UPROPERTY() TObjectPtr<UTextBlock> ExitPrompt;
	UPROPERTY() TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY() TObjectPtr<UProgressBar> SatietyBar;
	UPROPERTY() TObjectPtr<UProgressBar> SleepinessBar;
	UPROPERTY() TObjectPtr<UTextBlock> SatietyLabel;
	UPROPERTY() TObjectPtr<UTextBlock> SleepinessLabel;
	UPROPERTY() TObjectPtr<UTextBlock> AttackFeedback;
	UPROPERTY() TObjectPtr<UTextBlock> LoadStatus;
    int32 DisplayedPotions = INDEX_NONE;
    FName DisplayedSword;
    FName DisplayedBow = TEXT("Uninitialized");
	int32 DisplayedDay = INDEX_NONE;
	int32 DisplayedSilver = INDEX_NONE;
	float DisplayedHealth = -1.0f;
	float DisplayedMaxHealth = -1.0f;
	float DisplayedSatiety = -1.0f;
	float DisplayedFatigue = -1.0f;
	FString DisplayedControls;
    void RefreshItemPanel(FName Preferred);
    FName PanelKind;
    int32 PanelPrice = 0;
    TArray<FName> PanelIds;
	TArray<TPair<FText,FName>> PendingNotices;
	double NoticeEnd = 0;
    bool bTargetsCached = false;
    TArray<TWeakObjectPtr<AActor>> PromptActors;
    void RefreshPrompt();
    bool bDisplayedNearExit = false;
};
