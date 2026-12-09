#include "KapsWorld/Tavern/KapsTavernStation.h"

#include "Camera/PlayerCameraManager.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "KapsWorld/Dungeon/KapsDungeonDaySubsystem.h"
#include "UObject/UnrealType.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/TextBlock.h"
#include "Components/WidgetComponent.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "KapsWorld/Save/KapsCheckpointSubsystem.h"
#include "KapsWorld/UI/KapsDemoFlow.h"
#include "KapsWorld/Tavern/KapsNeedsSubsystem.h"
#include "Templates/UnrealTemplate.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "KapsTavern"

AKapsTavernStation::AKapsTavernStation()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(GetRootComponent());
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Visual->SetStaticMesh(CubeMesh.Object);
	}

	Prompt = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Prompt"));
	Prompt->SetupAttachment(GetRootComponent());
	Prompt->SetRelativeLocation(FVector(0, 0, 140));
	Prompt->SetHorizontalAlignment(EHTA_Center);
	Prompt->SetWorldSize(24.0f);
	Prompt->SetVisibility(false);
}

void AKapsTavernStation::BeginPlay()
{
    Super::BeginPlay();
    const FText Label = GetWorldLabel();
    if (Label.IsEmpty()) return;
    const auto Class = LoadClass<UUserWidget>(nullptr, TEXT("/Game/KapsWorld/UI/WBP_NPCName.WBP_NPCName_C"));
    if (!Class) return;
    Nameplate = NewObject<UWidgetComponent>(this);
    Nameplate->SetupAttachment(GetRootComponent());
    Nameplate->SetRelativeLocation(FVector(0, 0, 160));
    Nameplate->SetWidgetSpace(EWidgetSpace::Screen);
    Nameplate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Nameplate->SetDrawSize(FVector2D(240, 32));
    Nameplate->SetWidgetClass(Class);
    Nameplate->SetVisibility(false);
    Nameplate->RegisterComponent();
    Nameplate->InitWidget();
    if (auto* Widget = Nameplate->GetUserWidgetObject())
        if (auto* Text = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("SpeakerName")))) Text->SetText(Label);
}

void AKapsTavernStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	ACharacter* Player = Controller && Controller->IsLocalController() ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
	const bool bNear = IsPlayerInRange(Player);
	Prompt->SetVisibility(bNear && !Nameplate);
	if (Nameplate) Nameplate->SetVisibility(bNear);
	if (!bNear)
	{
		return;
	}

	if (APlayerCameraManager* Camera = Controller->PlayerCameraManager)
	{
		Prompt->SetWorldRotation((Camera->GetCameraLocation() - Prompt->GetComponentLocation()).Rotation());
	}

	if (bHandleKeyboardInput && Controller->WasInputKeyJustPressed(EKeys::E))
	{
		AKapsTavernStation* Closest = nullptr;
		double ClosestDistance = TNumericLimits<double>::Max();
		for (TActorIterator<AKapsTavernStation> It(GetWorld()); It; ++It)
		{
			AKapsTavernStation* Station = *It;
			if (Station->bHandleKeyboardInput && Station->IsPlayerInRange(Player))
			{
				const double Distance = FVector::DistSquared(Station->GetActorLocation(), Player->GetActorLocation());
				if (Distance < ClosestDistance)
				{
					Closest = Station;
					ClosestDistance = Distance;
				}
			}
		}
		if (Closest == this)
		{
			TryInteract(Player);
		}
	}

	const FText Text = GetWorld()->GetTimeSeconds() < FeedbackUntil ? Feedback : GetInteractionPrompt();
	if (!Prompt->Text.EqualTo(Text))
	{
		Prompt->SetText(Text);
	}
}

bool AKapsTavernStation::TryInteract(ACharacter* Player)
{
	const auto* Flow = GetWorld()->GetSubsystem<UKapsDemoFlow>();
	if (bInteractionInProgress || !HasAuthority() || !IsPlayerInRange(Player) || GetWorld()->IsPaused() ||
		LastInteractionFrame == GFrameCounter || Flow->HasItemPanel() || Flow->IsWoodcutting())
	{
		return false;
	}

	LastInteractionFrame = GFrameCounter;
	const TGuardValue<bool> Guard(bInteractionInProgress, true);
	const bool bSucceeded = UseStation(Player, Feedback);
	FeedbackUntil = GetWorld()->GetTimeSeconds() + 1.5;
	return bSucceeded;
}

bool AKapsTavernStation::IsPlayerInRange(const ACharacter* Player) const
{
	return IsValid(Player) && Player->IsPlayerControlled() && Player->GetWorld() == GetWorld() &&
		FVector::DistSquared(GetActorLocation(), Player->GetActorLocation()) <= FMath::Square(InteractionRadius);
}

FText AKapsTavernStation::GetInteractionPrompt() const
{
	return FText::GetEmpty();
}

bool AKapsTavernStation::UseStation(ACharacter* Player, FText& Result)
{
	return false;
}

AKapsTavernMeal::AKapsTavernMeal()
{
	Visual->SetRelativeScale3D(FVector(1.0, 0.65, 0.7));
	Visual->SetRelativeLocation(FVector(0, 0, 35));
}

FText AKapsTavernMeal::GetInteractionPrompt() const
{
	return FText::Format(LOCTEXT("MealPrompt", "E — поесть ({0} серебра)"), FText::AsNumber(SilverPrice));
}

bool AKapsTavernMeal::UseStation(ACharacter* Player, FText& Result)
{
	UKapsNeedsSubsystem* Needs = UGameInstance::GetSubsystem<UKapsNeedsSubsystem>(Player->GetGameInstance());
	const EKapsMealResult Meal = Needs ? Needs->TryBuyMeal(SilverPrice) : EKapsMealResult::Unavailable;
	switch (Meal)
	{
	case EKapsMealResult::Served:
		Result = LOCTEXT("Fed", "Сытость восстановлена");
		return true;
	case EKapsMealResult::AlreadyFull:
		Result = LOCTEXT("Full", "Вы уже сыты");
		return false;
	case EKapsMealResult::InsufficientSilver:
		Result = LOCTEXT("NeedSilver", "Недостаточно серебра");
		return false;
	default:
		Result = LOCTEXT("MealFailed", "Не удалось купить еду");
		return false;
	}
}

AKapsTavernBed::AKapsTavernBed()
{
	Visual->SetRelativeScale3D(FVector(1.8, 0.85, 0.4));
	Visual->SetRelativeLocation(FVector(0, 0, 20));
	RespawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("RespawnPoint"));
	RespawnPoint->SetupAttachment(GetRootComponent());
	RespawnPoint->SetRelativeLocation(FVector(120, 0, 100));
}

FText AKapsTavernBed::GetInteractionPrompt() const
{
	return LOCTEXT("BedPrompt", "E — поспать и сохраниться");
}

bool AKapsTavernBed::UseStation(ACharacter* Player, FText& Result)
{
	UKapsCheckpointSubsystem* Checkpoint = UGameInstance::GetSubsystem<UKapsCheckpointSubsystem>(Player->GetGameInstance());
	const bool bSaved = Checkpoint && Checkpoint->TrySleep(Player, RespawnPoint->GetComponentTransform());
	Result = bSaved ? LOCTEXT("Slept", "Наступил новый день. Игра сохранена.") :
		LOCTEXT("SleepFailed", "Не удалось сохранить игру");
	return bSaved;
}

#undef LOCTEXT_NAMESPACE

FText AKapsTownService::GetWorldLabel() const
{
    return bUseDialogue || Service == EKapsTownService::Resident ? Speaker : FText::GetEmpty();
}

FText AKapsTownService::GetInteractionPrompt() const
{
    if (bUseDialogue || Service==EKapsTownService::Resident) return FText::Format(FText::FromString(TEXT("E — поговорить · {0}")),Speaker);
    const UKapsLootSubsystem* Loot = GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
    if (Service == EKapsTownService::DepthPassage)
    {
        if (!RequiredBossId.IsNone() && !GetGameInstance()->GetSubsystem<UKapsDungeonDaySubsystem>()->IsEnemyDefeated(RequiredBossId,true))
            return FText::FromString(TEXT("Проход закрыт · победите стража"));
        return FText::Format(FText::FromString(TEXT("E — {0}")), DestinationLabel);
    }
    if (Service == EKapsTownService::TownPassage) return FText::FromString(TEXT("E — выйти в город"));
    if (Service == EKapsTownService::DungeonPassage) return FText::FromString(TEXT("E — войти в подземелье"));
    if (Service == EKapsTownService::Apothecary) return FText::Format(FText::FromString(TEXT("E — купить зелье · {0} серебра")), FText::AsNumber(Price));
    return FText::FromString(Service == EKapsTownService::Smith || Service == EKapsTownService::SwordSmith ?
        TEXT("E — кузница") : TEXT("E — улучшить характеристики"));

}

bool AKapsTownService::UseStation(ACharacter* Player, FText& Result)
{
    if (bUseDialogue || Service==EKapsTownService::Resident) return GetWorld()->GetSubsystem<UKapsDemoFlow>()->OpenDialogue(this);
    UKapsLootSubsystem* Loot = GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
    if (Service == EKapsTownService::DepthPassage)
    {
        if (!RequiredBossId.IsNone() && !GetGameInstance()->GetSubsystem<UKapsDungeonDaySubsystem>()->IsEnemyDefeated(RequiredBossId,true))
        {
            Result = GetInteractionPrompt();
            return false;
        }
        Result = DestinationLabel;
        return GetGameInstance()->GetSubsystem<UKapsCheckpointSubsystem>()->Travel(Player, DestinationMap, DestinationArrivalTag);
    }
    if (Service == EKapsTownService::TownPassage || Service == EKapsTownService::DungeonPassage)
    {
        const FName Destination(Service == EKapsTownService::TownPassage ? TEXT("/Game/Maps/KapsTown") : TEXT("/Game/Maps/KapsTaskRoute"));
        const bool Opened = GetGameInstance()->GetSubsystem<UKapsCheckpointSubsystem>()->Travel(Player, Destination);
        Result = FText::FromString(Opened ? TEXT("Переход") : TEXT("Проход закрыт"));
        return Opened;
    }
    bool Success = false;
    if (Service == EKapsTownService::Apothecary)
    {
        Success = Loot->BuyPotion(Price);
        Result = FText::FromString(TEXT("Зелье в быстром слоте · Q"));
    }
    else
    {
        const bool Smith = Service == EKapsTownService::SwordSmith || Service == EKapsTownService::Smith;
        Success = GetWorld()->GetSubsystem<UKapsDemoFlow>()->OpenItemPanel(Smith ? TEXT("Smith") : TEXT("Trainer"),Price);
        Result = GetInteractionPrompt();
    }
    if (!Success) Result = FText::FromString(TEXT("Услуга недоступна · проверь серебро"));
    return Success;
}
