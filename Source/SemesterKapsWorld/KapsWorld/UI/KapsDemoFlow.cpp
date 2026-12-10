#include "KapsWorld/UI/KapsDemoFlow.h"
#include "KapsWorld/UI/KapsWarningWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ComboBoxString.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/PanelWidget.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "KapsWorld/UI/KapsMusicSubsystem.h"
#include "Components/ChildActorComponent.h"
#include "KapsWorld/Dungeon/KapsDungeonKeySubsystem.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/TextRenderComponent.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Dangen/DungeonGenerator.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "KapsWorld/Dungeon/KapsDungeonDaySubsystem.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "KapsWorld/Loot/KapsLootChest.h"
#include "KapsWorld/Quests/KapsSideQuestSubsystem.h"
#include "KapsWorld/Save/KapsCheckpointSubsystem.h"
#include "KapsWorld/Tavern/KapsNeedsSubsystem.h"
#include "KapsWorld/Tavern/KapsTavernStation.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/PackageName.h"
#include "UObject/UnrealType.h"
#include "Brushes/SlateColorBrush.h"

namespace
{
	constexpr const TCHAR* GameMap = TEXT("/Game/Dangen/LevelDangen");
	constexpr const TCHAR* TaskRoute = TEXT("/Game/Maps/KapsTaskRoute");
	constexpr const TCHAR* MenuMap = TEXT("/Game/Maps/KapsMainMenu");
	const FLinearColor Cyan(0.15f, 0.85f, 0.8f);
	float Number(const UObject* Object, const FName Name, float Fallback)
	{
		if (Object)
			if (const FNumericProperty* P = FindFProperty<FNumericProperty>(Object->GetClass(), Name))
			{
				const void* Value = P->ContainerPtrToValuePtr<void>(Object);
				return P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(Value) : P->GetSignedIntPropertyValue(Value);
			}
		return Fallback;
	}

}

AKapsMenuGameMode::AKapsMenuGameMode()
{
	DefaultPawnClass = nullptr;
	bStartPlayersAsSpectators = true;
}

AKapsDemoExit::AKapsDemoExit()
{
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("ExitLight")); Light->SetupAttachment(Root);
	Light->SetLightColor(FLinearColor(0.1f, 1.0f, 0.75f)); Light->SetAttenuationRadius(650.0f);
	Light->SetRelativeLocation(FVector(0, 0, 100)); Light->SetCastShadows(false);
	Beacon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beacon")); Beacon->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded()) Beacon->SetStaticMesh(Sphere.Object);
	Beacon->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.5f));
	Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision); Beacon->SetCastShadow(false);
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ExitLabel")); Label->SetupAttachment(Root);
	Label->SetText(FText::FromString(TEXT("ВЫХОД"))); Label->SetWorldSize(35);
	Label->SetHorizontalAlignment(EHTA_Center); Label->SetTextRenderColor(FColor(60, 255, 210));
	Label->SetRelativeLocation(FVector(0, 0, 180)); Label->SetRelativeRotation(FRotator(70, 0, 0));
	SetActorEnableCollision(false);
}

void AKapsDemoExit::UpdateProximity(float Distance)
{
	const float Near = FMath::Clamp(1.0f - Distance / 1100.0f, 0.0f, 1.0f);
	Light->SetIntensity(18000.0f * Near * Near);
	Beacon->SetVisibility(Distance < 650.0f);
	Label->SetVisibility(Distance < 450.0f);
}

bool UKapsDemoFlow::DoesSupportWorldType(EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

TStatId UKapsDemoFlow::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UKapsDemoFlow, STATGROUP_Tickables); }

void UKapsDemoFlow::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	if (!PC || !PC->IsLocalController()) return;
	if (UKapsCheckpointSubsystem* Checkpoint = GetWorld()->GetGameInstance()->GetSubsystem<UKapsCheckpointSubsystem>())
	{
		Checkpoint->ApplyPendingPlayerState(PC->GetCharacter());
	}
	if (!bReady)
	{
		bReady = true;
		if (UKapsNeedsSubsystem* Needs = UGameInstance::GetSubsystem<UKapsNeedsSubsystem>(GetWorld()->GetGameInstance()))
		{
			Needs->OnNeedsChanged.AddUniqueDynamic(this, &UKapsDemoFlow::OnNeedsChanged);
		}
		const FString MapName = UGameplayStatics::GetCurrentLevelName(this, true);
		bLegacyDungeon = MapName == TEXT("LevelDangen");
		ShowScreen(MapName == TEXT("KapsMainMenu")
			? EKapsDemoScreen::Menu : EKapsDemoScreen::Playing);
	}
	if (Screen != EKapsDemoScreen::Playing) return;
	auto* Loot = GetWorld()->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
    if (PC->WasInputKeyJustPressed(EKeys::E) && !ItemPanel && !IsWoodcutting() && PC->GetPawn())
    {
        TArray<AActor*> Nearby;
        PC->GetPawn()->GetOverlappingActors(Nearby, AKapsLootChest::StaticClass());
        AKapsLootChest* Closest = nullptr;
        for (AActor* Actor : Nearby)
        {
            auto* Chest = CastChecked<AKapsLootChest>(Actor);
            if (Chest->CanCollect(PC->GetPawn()) && (!Closest || Chest->GetDistanceTo(PC->GetPawn()) < Closest->GetDistanceTo(PC->GetPawn())))
                Closest = Chest;
        }
        if (Closest) Closest->TryOpen(PC->GetPawn());
    }
    if (PC->WasInputKeyJustPressed(EKeys::I))
    {
        if (ItemPanel) CloseItemPanel();
        else OpenItemPanel(TEXT("Inventory"));
    }
    if (!IsWoodcutting() && PC->WasInputKeyJustPressed(EKeys::Q))
        NotifyPickup(FText::FromString(Loot->DrinkPotion(PC->GetCharacter()) ? TEXT("Зелье выпито · здоровье восстановлено") :
            Loot->GetPotionCount() == 0 ? TEXT("В слоте нет зелий") : TEXT("Здоровье уже полное")));
    ElapsedSinceSample += DeltaTime;
	if (ElapsedSinceSample >= 0.20f)
	{
		const float Interval = ElapsedSinceSample;
		ElapsedSinceSample = 0.0f;
		ReadPlayerState();
		if (PC->GetPawn() && Health <= 0.0f) { ShowScreen(EKapsDemoScreen::Death); return; }
		if (PC->GetPawn())
		{
			if (UKapsNeedsSubsystem* Needs = UGameInstance::GetSubsystem<UKapsNeedsSubsystem>(GetWorld()->GetGameInstance()))
			{
				Needs->AdvanceAwakeTime(Interval);
                const float Cycle = FMath::Max(.1f, Needs->RecoveryInterval);
                RecoveryElapsed += Interval;
                if (RecoveryElapsed >= Cycle)
                {
                    const int32 Cycles = FMath::FloorToInt(RecoveryElapsed / Cycle);
                    RecoveryElapsed = FMath::Fmod(RecoveryElapsed, Cycle);
                    UKapsLootSubsystem::HealLivingPlayer(PC->GetCharacter(), Cycles * Needs->GetRecoveryFraction() * MaxHealth);
                }
			}
		}
		if (Overlay)
		{
			Overlay->RefreshVitals();
		}
	}
	if (bLegacyDungeon && !IsValid(Exit)) CreateExit();
	if (IsValid(Exit) && PC->GetPawn())
	{
		const float Distance = FVector::Dist2D(PC->GetPawn()->GetActorLocation(), Exit->GetActorLocation());
		Exit->UpdateProximity(Distance); bNearExit = Distance <= 180.0f;
		if (bNearExit && PC->WasInputKeyJustPressed(EKeys::E)) { ShowScreen(EKapsDemoScreen::Victory); return; }
	}
	if (PC->WasInputKeyJustPressed(EKeys::Escape) && !ItemPanel) ShowScreen(EKapsDemoScreen::Pause);
}

void UKapsDemoFlow::ReadPlayerState()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn) return;
	TArray<UActorComponent*> Components; Pawn->GetComponents(Components);
	for (UActorComponent* C : Components)
		if (C->GetClass()->GetName().Contains(TEXT("BPC_Attributes")))
		{
			if (HealthSource != C)
			{
				HealthSource = C;
				if (const FMulticastDelegateProperty* Death = FindFProperty<FMulticastDelegateProperty>(C->GetClass(), TEXT("OnDeath")))
				{
					FScriptDelegate D; D.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UKapsDemoFlow, PlayerDied));
					Death->AddDelegate(D, C, Death->ContainerPtrToValuePtr<void>(C));
				}
			}
			MaxHealth = Number(C, TEXT("MaxHealth"), 100);
			Health = Number(C, TEXT("CurrentsHealth"), Number(C, TEXT("CurrentHealth"), MaxHealth));
			break;
		}
    const auto* Inventory = GetWorld()->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
    const FObjectPropertyBase* ActiveMount = FindFProperty<FObjectPropertyBase>(Pawn->GetClass(), TEXT("EquippedWeapon"));
    const auto* Mount = ActiveMount ? Cast<UChildActorComponent>(ActiveMount->GetObjectPropertyValue_InContainer(Pawn)) : nullptr;
    const AActor* Weapon = Mount ? Mount->GetChildActor() : nullptr;
    if (!Weapon && PC->GetCharacter())
        UKapsCheckpointSubsystem::EquipPlayerSlot(*PC->GetCharacter(), 0);
    const bool bBow = Weapon && Weapon->GetClass()->GetName().Contains(TEXT("Bow"));
    WeaponHints = FString::Printf(TEXT("1  %s%s"),
        bBow ? TEXT("") : TEXT("• "), *Inventory->GetSwordName(Inventory->GetActiveSword()).ToString());
    BowHint = FString::Printf(TEXT("2  %s%s"), bBow ? TEXT("• ") : TEXT(""), Inventory->OwnsBow() ? *Inventory->GetSwordName(Inventory->EquippedBow()).ToString() : TEXT("Лук · закрыт"));
    const int32 Potions = Inventory->GetPotionCount();
    PotionHint = Potions >= 2 ? FString::FromInt(Potions) : FString();
}

void UKapsDemoFlow::CreateExit()
{
	for (TActorIterator<ADungeonGenerator> It(GetWorld()); It; ++It)
	{
		if (It->Rooms.IsEmpty()) continue;
		const FPlacedRoom* Room = &It->Rooms.Last();
		for (const FPlacedRoom& R : It->Rooms) if (R.Kind == ERoomKind::End) { Room = &R; break; }
		const float X = (Room->CenterX + 0.5f) * It->CellSize - (It->bCenterOnActor ? It->GridW * It->CellSize * 0.5f : 0);
		const float Y = (Room->CenterY + 0.5f) * It->CellSize - (It->bCenterOnActor ? It->GridH * It->CellSize * 0.5f : 0);
		Exit = GetWorld()->SpawnActor<AKapsDemoExit>(It->GetActorTransform().TransformPosition(FVector(X, Y, 85)), FRotator::ZeroRotator);
		return;
	}
}

void UKapsDemoFlow::ShowScreen(EKapsDemoScreen NewScreen)
{
	ClearAttackFeedback();
    CloseItemPanel();
	Screen = NewScreen;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC) return;
	const bool bModal = Screen != EKapsDemoScreen::Playing;
	// The empty menu level keeps ticking so AmbientSound/music can play normally.
	UGameplayStatics::SetGamePaused(this, bModal && Screen != EKapsDemoScreen::Menu);
	PC->bShowMouseCursor = true;
	if (Overlay) Overlay->RemoveFromParent();
	const TCHAR* WidgetPath = bModal
        ? TEXT("/Game/KapsWorld/UI/WBP_FlowScreen.WBP_FlowScreen_C")
        : TEXT("/Game/KapsWorld/UI/WBP_PlayerHUD.WBP_PlayerHUD_C");
    UClass* ScreenClass = LoadClass<UKapsDemoWidget>(nullptr, WidgetPath);
    Overlay = ScreenClass ? CreateWidget<UKapsDemoWidget>(PC, ScreenClass) : nullptr;
    if (!ensure(Overlay)) return;
	Overlay->Build();
	Overlay->RefreshVitals();
	Overlay->RefreshNeeds();
	Overlay->AddToViewport(100);
	if (bModal)
	{
		FInputModeUIOnly Mode; Mode.SetWidgetToFocus(Overlay->TakeWidget()); PC->SetInputMode(Mode);
		Overlay->SetKeyboardFocus();
	}
	else { FInputModeGameOnly Mode; Mode.SetConsumeCaptureMouseDown(false); PC->SetInputMode(Mode); }
}
void UKapsDemoFlow::Play()
{
	UGameInstance* GameInstance = GetWorld()->GetGameInstance();
	GameInstance->GetSubsystem<UKapsCheckpointSubsystem>()->StartNewRun();
	const bool bUseTaskRoute = FPackageName::DoesPackageExist(TaskRoute);
	if (bUseTaskRoute)
	{
		// The integration route starts after the hero's journey to the mountain.
		GameInstance->GetSubsystem<UKapsNeedsSubsystem>()->ChangeNeeds(-25.0f, 20.0f);
	}

	UGameplayStatics::SetGamePaused(this, false);
	UGameplayStatics::OpenLevel(this, FName(bUseTaskRoute ? TaskRoute : GameMap));
}

bool UKapsDemoFlow::Continue()
{
	return GetWorld()->GetGameInstance()->GetSubsystem<UKapsCheckpointSubsystem>()->TryLoadCheckpoint();
}

bool UKapsDemoFlow::TryFinishWithElixir()
{
	if (Screen != EKapsDemoScreen::Playing || !ElixirEpilogue.IsEmpty())
	{
		return false;
	}

	const UKapsSideQuestSubsystem* Quest = UGameInstance::GetSubsystem<UKapsSideQuestSubsystem>(GetWorld()->GetGameInstance());
	if (!Quest) return false;
    if (!GetWorld()->GetGameInstance()->GetSubsystem<UKapsDungeonKeySubsystem>()->HasBothKeys())
	{
        NotifyPickup(FText::FromString(TEXT("Для эликсира нужны ключ стража и ключ путника")));
		return false;
	}

	if (UGameplayStatics::GetCurrentLevelName(this, true) == TEXT("KapsDepthThree") &&
        !GetWorld()->GetGameInstance()->GetSubsystem<UKapsDungeonDaySubsystem>()->IsEnemyDefeated(TEXT("Depth3.Guardian"),true))
    {
        NotifyPickup(FText::FromString(TEXT("Эликсир охраняет страж последней глубины")));
        return false;
    }
    ElixirEpilogue = Quest->GetElixirEpilogue();
	ShowScreen(EKapsDemoScreen::Victory);
	return true;
}
void UKapsDemoFlow::Menu() { UGameplayStatics::SetGamePaused(this, false); UGameplayStatics::OpenLevel(this, FName(MenuMap)); }
void UKapsDemoFlow::Resume() { ShowScreen(EKapsDemoScreen::Playing); }

void UKapsDemoFlow::ShowHit(float Damage)
{
    if (!Overlay || GetWorld()->GetTimerManager().IsTimerActive(AttackFeedbackTimer)) return;
    Overlay->SetAttackFeedback(FText::FromString(FString::Printf(TEXT("Попадание · %.0f урона"), Damage)));
    GetWorld()->GetTimerManager().SetTimer(HitFeedbackTimer, this, &UKapsDemoFlow::ClearAttackFeedback, 0.35f);
}

void UKapsDemoFlow::ShowAttackCooldown(float RemainingSeconds)
{
	if (GetWorld()->GetTimerManager().IsTimerActive(AttackFeedbackTimer))
	{
		return;
	}
	GetWorld()->GetTimerManager().ClearTimer(HitFeedbackTimer);
	RejectedAttackCost = 0.0f;
	AttackReadyAt = GetWorld()->GetTimeSeconds() + RemainingSeconds;
	GetWorld()->GetTimerManager().SetTimer(AttackFeedbackTimer, this, &UKapsDemoFlow::RefreshAttackCooldown, 0.05f, true);
	RefreshAttackCooldown();
}

void UKapsDemoFlow::RefreshAttackCooldown()
{
	const float Remaining = AttackReadyAt - GetWorld()->GetTimeSeconds();
	if (Remaining <= 0.0f)
	{
		ClearAttackFeedback();
		return;
	}
	if (Overlay)
	{
		Overlay->SetAttackFeedback(FText::FromString(FString::Printf(
			TEXT("АТАКА НА ПЕРЕЗАРЯДКЕ · %.1f с — лучше отступить"),
			FMath::CeilToFloat(Remaining * 10.0f) * 0.1f)));
	}
}

void UKapsDemoFlow::ShowAttackNeeds(float Cost)
{
	GetWorld()->GetTimerManager().ClearTimer(AttackFeedbackTimer);
	GetWorld()->GetTimerManager().ClearTimer(HitFeedbackTimer);
	RejectedAttackCost = Cost;
	if (Overlay)
	{
		Overlay->SetAttackFeedback(NSLOCTEXT("KapsDemo", "AttackNeeds", "НЕДОСТАТОЧНО СЫТОСТИ — поешь в таверне"));
	}
}

void UKapsDemoFlow::ClearAttackFeedback()
{
	GetWorld()->GetTimerManager().ClearTimer(HitFeedbackTimer);
	RejectedAttackCost = 0.0f;
	GetWorld()->GetTimerManager().ClearTimer(AttackFeedbackTimer);
	if (Overlay)
	{
		Overlay->SetAttackFeedback(FText::GetEmpty());
	}
}

void UKapsDemoFlow::OnNeedsChanged()
{
	if (Overlay)
	{
		Overlay->RefreshNeeds();
	}
	const UKapsNeedsSubsystem* Needs = UGameInstance::GetSubsystem<UKapsNeedsSubsystem>(GetWorld()->GetGameInstance());
	if (RejectedAttackCost > 0.0f && Needs && Needs->CanSpendAttackSatiety(RejectedAttackCost))
	{
		ClearAttackFeedback();
	}
}
void UKapsDemoFlow::PlayerDied()
{
	if (Screen == EKapsDemoScreen::Playing && HealthSource &&
		Number(HealthSource, TEXT("CurrentsHealth"), Number(HealthSource, TEXT("CurrentHealth"), 1)) <= 0)
		ShowScreen(EKapsDemoScreen::Death);
}
void UKapsDemoFlow::Quit() { UKismetSystemLibrary::QuitGame(this, UGameplayStatics::GetPlayerController(this, 0), EQuitPreference::Quit, false); }

void UKapsDemoWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	UTexture2D* ButtonTexture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/KapsWorld/UI/Art/T_Button_BlueSteel.T_Button_BlueSteel"));
	if (ButtonTexture && WidgetTree)
	{
		WidgetTree->ForEachWidget([ButtonTexture](UWidget* Widget)
		{
			UButton* Button = Cast<UButton>(Widget);
			if (!Button || !Button->GetChildAt(0)) return;
			bool bContainsText = false;
			UWidgetTree::ForWidgetAndChildren(Button->GetChildAt(0), [&bContainsText](UWidget* Child)
			{
				bContainsText |= Child->IsA<UTextBlock>();
			});
			if (!bContainsText) return;
			FButtonStyle Style = Button->GetStyle();
			Style.Normal.SetResourceObject(ButtonTexture);
			Style.Hovered.SetResourceObject(ButtonTexture);
			Style.Pressed.SetResourceObject(ButtonTexture);
			Style.Normal.DrawAs = ESlateBrushDrawType::Image;
			Style.Hovered.DrawAs = ESlateBrushDrawType::Image;
			Style.Pressed.DrawAs = ESlateBrushDrawType::Image;
			Style.Hovered.TintColor = FSlateColor(FLinearColor(1.25f, 1.25f, 1.25f, 1.f));
			Style.Pressed.TintColor = FSlateColor(FLinearColor(0.65f, 0.65f, 0.65f, 1.f));
			Button->SetStyle(Style);
		});
	}
}

void UKapsDemoWidget::SetStatusFill(FName ImageName, float Fraction)
{
    if (auto* Image = Cast<UImage>(GetWidgetFromName(ImageName)))
        if (auto* Material = Image->GetDynamicMaterial()) Material->SetScalarParameterValue(TEXT("Fill"), FMath::Clamp(Fraction,0.f,1.f));
}

void UKapsDemoWidget::Build()
{
	UKapsDemoFlow* Flow = GetWorld()->GetSubsystem<UKapsDemoFlow>();
    auto Label = [this](FName Name) { return Cast<UTextBlock>(GetWidgetFromName(Name)); };
    if (Flow->Screen == EKapsDemoScreen::Playing)
    {
        HealthLabel = Label(TEXT("HealthText"));
        SatietyLabel = Label(TEXT("SatietyText"));
        SleepinessLabel = Label(TEXT("SleepinessText"));
        Controls = Label(TEXT("EquipmentText"));
        ProgressLabel = Label(TEXT("DayText"));
        ExitPrompt = Label(TEXT("PromptText"));
        AttackFeedback = Label(TEXT("AttackText"));
        HealthBar = Cast<UProgressBar>(GetWidgetFromName(TEXT("HealthFill")));
        SatietyBar = Cast<UProgressBar>(GetWidgetFromName(TEXT("SatietyFill")));
        SleepinessBar = Cast<UProgressBar>(GetWidgetFromName(TEXT("SleepinessFill")));
        for (const FString& Stat : {FString(TEXT("Health")),FString(TEXT("Satiety")),FString(TEXT("Sleepiness"))})
            if (auto* Image = Cast<UImage>(GetWidgetFromName(FName(Stat+TEXT("Gradient")))))
                if (auto* MID = Image->GetDynamicMaterial())
                {
                    const FString Path = TEXT("/Game/KapsWorld/UI/Art/T_") + Stat + TEXT("Fill");
                    MID->SetTextureParameterValue(TEXT("Gradient"),LoadObject<UTexture2D>(nullptr,*Path));
                }
        for (FName Name : {FName(TEXT("NoticePlate")), FName(TEXT("NoticeIcon"))})
            if (auto* Piece=GetWidgetFromName(Name)) Piece->SetVisibility(ESlateVisibility::Collapsed);
        SetVisibility(ESlateVisibility::HitTestInvisible);
        return;
    }
    const bool bMenu = Flow->Screen == EKapsDemoScreen::Menu;
    const bool bDeath = Flow->Screen == EKapsDemoScreen::Death;
    const bool bVictory = Flow->Screen == EKapsDemoScreen::Victory;
    if (bMenu && WidgetTree && WidgetTree->RootWidget)
    {
        UTexture2D* Background = LoadObject<UTexture2D>(nullptr, TEXT("/Game/KapsWorld/UI/Art/T_MainMenu_Background.T_MainMenu_Background"));
        UTexture2D* PanelTexture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/KapsWorld/UI/Art/T_MainMenu_Panel.T_MainMenu_Panel"));
        UCanvasPanel* Canvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
        if (Background && PanelTexture && Canvas)
        {
            if (UWidget* OldBackdrop = GetWidgetFromName(TEXT("Backdrop")))
                OldBackdrop->SetVisibility(ESlateVisibility::Collapsed);
            UImage* Backdrop = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
            Backdrop->SetBrushFromTexture(Background);
            Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
            UCanvasPanelSlot* BackgroundSlot = Canvas->AddChildToCanvas(Backdrop);
            BackgroundSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
            BackgroundSlot->SetOffsets(FMargin(0.f));
            BackgroundSlot->SetZOrder(-100);
            UImage* PanelImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
            PanelImage->SetBrushFromTexture(PanelTexture);
            PanelImage->SetVisibility(ESlateVisibility::HitTestInvisible);
            UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(PanelImage);
            PanelSlot->SetAnchors(FAnchors(0.f, 0.5f));
            PanelSlot->SetAlignment(FVector2D(0.f, 0.5f));
            PanelSlot->SetPosition(FVector2D(40.f, 0.f));
            PanelSlot->SetSize(FVector2D(500.f, 800.f));
            PanelSlot->SetZOrder(-50);
            const TArray<TPair<FName, float>> Positions = {
                {TEXT("ScreenTitle"), -320.f}, {TEXT("Description"), -240.f},
                {TEXT("NewRun"), -130.f}, {TEXT("LoadRun"), -65.f},
                {TEXT("ExitGame"), 0.f}, {TEXT("Help"), 110.f}
            };
            for (const auto& Item : Positions)
                if (UWidget* Control = GetWidgetFromName(Item.Key))
                    if (UCanvasPanelSlot* ControlSlot = Cast<UCanvasPanelSlot>(Control->Slot))
                    {
                        ControlSlot->SetAnchors(FAnchors(0.f, 0.5f));
                        ControlSlot->SetAlignment(FVector2D(0.f, 0.5f));
                        ControlSlot->SetPosition(FVector2D(85.f, Item.Value));
                        ControlSlot->SetSize(FVector2D(410.f, Item.Key == TEXT("Help") ? 150.f : 54.f));
                    }
        }
    }
    Label(TEXT("ScreenTitle"))->SetText(FText::FromString(bMenu ? TEXT("KapsWorld") :
        bDeath ? TEXT("Вы погибли") : bVictory ? TEXT("Спасибо за игру") : TEXT("Пауза")));
    LoadStatus = Label(TEXT("Description"));
    LoadStatus->SetAutoWrapText(true);
    LoadStatus->SetText(bVictory ? Flow->GetElixirEpilogue() : FText::FromString(bMenu ?
        TEXT("Найдите эликсир для матери.") : bDeath ? TEXT("Вернитесь к последнему ночлегу.") : TEXT("")));
    auto Bind = [this](FName Name, FName Action, bool bVisible)
    {
        UButton* Button = CastChecked<UButton>(GetWidgetFromName(Name));
        if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/KapsWorld/UI/Art/T_Button_BlueSteel.T_Button_BlueSteel")))
        {
            FButtonStyle Style = Button->GetStyle();
            for (FSlateBrush* Brush : {&Style.Normal, &Style.Hovered, &Style.Pressed})
            {
                Brush->SetResourceObject(Texture);
                Brush->DrawAs = ESlateBrushDrawType::Image;
                Brush->TintColor = FSlateColor(FLinearColor::White);
            }
            Button->SetBackgroundColor(FLinearColor::White);
            Button->SetStyle(Style);
        }
        FScriptDelegate Event;
        Event.BindUFunction(this, Action);
        Button->OnClicked.AddUnique(Event);
        Button->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    };
    Bind(TEXT("NewRun"), GET_FUNCTION_NAME_CHECKED(UKapsDemoWidget, PlayClicked), bMenu || bDeath || bVictory);
    Bind(TEXT("LoadRun"), GET_FUNCTION_NAME_CHECKED(UKapsDemoWidget, ContinueClicked), (bMenu || bDeath) &&
        GetGameInstance()->GetSubsystem<UKapsCheckpointSubsystem>()->HasCheckpoint());
    Bind(TEXT("ResumeRun"), GET_FUNCTION_NAME_CHECKED(UKapsDemoWidget, ResumeClicked), Flow->Screen == EKapsDemoScreen::Pause);
    Bind(TEXT("BackMenu"), GET_FUNCTION_NAME_CHECKED(UKapsDemoWidget, MenuClicked), !bMenu);
    Bind(TEXT("ExitGame"), GET_FUNCTION_NAME_CHECKED(UKapsDemoWidget, QuitClicked), true);
    if (bMenu || Flow->Screen == EKapsDemoScreen::Pause)
    {
        if (UButton* ExitButton = Cast<UButton>(GetWidgetFromName(TEXT("ExitGame"))))
        {
            if (UPanelWidget* Panel = ExitButton->GetParent())
            {
                UTextBlock* VolumeLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
                VolumeLabel->SetText(FText::FromString(TEXT("Громкость музыки")));
                Panel->AddChild(VolumeLabel);
                USlider* VolumeSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
                if (UKapsMusicSubsystem* Music = GetGameInstance()->GetSubsystem<UKapsMusicSubsystem>())
                    VolumeSlider->SetValue(Music->GetMusicVolume());
                VolumeSlider->OnValueChanged.AddDynamic(this, &UKapsDemoWidget::MusicVolumeChanged);
                Panel->AddChild(VolumeSlider);
                if (UCanvasPanelSlot* LabelSlot = Cast<UCanvasPanelSlot>(VolumeLabel->Slot))
                {
                    LabelSlot->SetAnchors(FAnchors(1.f, 1.f));
                    LabelSlot->SetPosition(FVector2D(-390.f, -95.f));
                    LabelSlot->SetSize(FVector2D(340.f, 30.f));
                }
                if (UCanvasPanelSlot* SliderSlot = Cast<UCanvasPanelSlot>(VolumeSlider->Slot))
                {
                    SliderSlot->SetAnchors(FAnchors(1.f, 1.f));
                    SliderSlot->SetPosition(FVector2D(-390.f, -58.f));
                    SliderSlot->SetSize(FVector2D(320.f, 30.f));
                }
            }
        }
    }
    Label(TEXT("Help"))->SetVisibility(bMenu ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UKapsDemoWidget::MusicVolumeChanged(float Value)
{
    if (UKapsMusicSubsystem* Music = GetGameInstance()->GetSubsystem<UKapsMusicSubsystem>())
        Music->SetMusicVolume(Value);
}

void UKapsDemoFlow::RefreshPlayerHUD()
{
    if (Screen != EKapsDemoScreen::Playing || !Overlay) return;
    ReadPlayerState();
    Overlay->RefreshVitals();
}

void UKapsDemoFlow::SelectBow()
{
    auto* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
    if (!Player || Screen != EKapsDemoScreen::Playing || ItemPanel) return;
    if (GetWorld()->GetGameInstance()->GetSubsystem<UKapsLootSubsystem>()->OwnsBow())
    {
        UKapsCheckpointSubsystem::EquipPlayerSlot(*Player,1);
        RefreshPlayerHUD();
    }
    else NotifyPickup(FText::FromString(TEXT("Лук можно найти в сундуке или купить у кузнеца")));
}

void UKapsDemoFlow::NotifyPickup(const FText& Message, FName Icon)
{
    if (Overlay && Screen == EKapsDemoScreen::Playing) Overlay->ShowPickup(Message,Icon);
}

bool UKapsDemoFlow::OpenItemPanel(FName Kind, int32 Price)
{
    if (Screen != EKapsDemoScreen::Playing || ItemPanel) return false;
    auto* PC = GetWorld()->GetFirstPlayerController();
    const FString Name = TEXT("WBP_") + Kind.ToString();
    const FString Path = FString::Printf(TEXT("/Game/KapsWorld/UI/%s.%s_C"), *Name, *Name);
    auto* Class = LoadClass<UKapsDemoWidget>(nullptr, *Path);
    if (!PC || !Class) return false;
    ItemPanel = CreateWidget<UKapsDemoWidget>(PC, Class);
    if (!ItemPanel) return false;
    ItemPanel->BuildItemPanel(Kind, Price);
    ItemPanel->AddToViewport(120);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(ItemPanel->TakeWidget());
    PC->SetInputMode(Mode);
    return true;
}

void UKapsDemoFlow::CloseItemPanel()
{
    if (!ItemPanel) return;
    ItemPanel->RemoveFromParent();
    ItemPanel = nullptr;
    if (auto* PC = GetWorld()->GetFirstPlayerController()) PC->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
}

void UKapsDemoWidget::BuildItemPanel(FName Kind, int32 Price)
{
    PanelKind = Kind;
    PanelPrice = Price;
    auto* List = CastChecked<UComboBoxString>(GetWidgetFromName(TEXT("Choices")));
    List->OnSelectionChanged.AddDynamic(this, &UKapsDemoWidget::PanelSelection);
    CastChecked<UButton>(GetWidgetFromName(TEXT("Confirm")))->OnClicked.AddDynamic(this, &UKapsDemoWidget::PanelPrimary);
    CastChecked<UButton>(GetWidgetFromName(TEXT("Sell")))->OnClicked.AddDynamic(this, &UKapsDemoWidget::PanelSell);
    CastChecked<UButton>(GetWidgetFromName(TEXT("Close")))->OnClicked.AddDynamic(this, &UKapsDemoWidget::PanelClose);
    GetWidgetFromName(TEXT("Sell"))->SetVisibility(Kind == TEXT("Smith") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    RefreshItemPanel(NAME_None);
}

void UKapsDemoWidget::RefreshItemPanel(FName Preferred)
{
    const auto* Loot = GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
    auto* List = CastChecked<UComboBoxString>(GetWidgetFromName(TEXT("Choices")));
    List->ClearOptions();
    const bool Trainer = PanelKind == TEXT("Trainer");
    PanelIds = Trainer ? TArray<FName>{TEXT("Strength"),TEXT("Health"),TEXT("Endurance")} : Loot->GetCatalogIds(PanelKind == TEXT("Inventory"));
    if (PanelKind == TEXT("Smith")) PanelIds.Remove(TEXT("StarterSword"));
    const TCHAR* Stats[] = {TEXT("Базовая сила"),TEXT("Максимум HP"),TEXT("Выносливость")};
    for (int32 I=0; I<PanelIds.Num(); ++I)
        List->AddOption(Trainer ? FString(Stats[I]) : Loot->GetSwordName(PanelIds[I]).ToString());
    List->SetSelectedIndex(FMath::Max(0,PanelIds.IndexOfByKey(Preferred)));
}

void UKapsDemoWidget::PanelSelection(FString Selected, ESelectInfo::Type Reason)
{
    const int32 Index = CastChecked<UComboBoxString>(GetWidgetFromName(TEXT("Choices")))->GetSelectedIndex();
    if (!PanelIds.IsValidIndex(Index)) return;
    const auto* Loot = GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
    const FName Id = PanelIds[Index];
    const auto* Row = Loot->FindSword(Id);
    auto* Icon = CastChecked<UImage>(GetWidgetFromName(TEXT("ItemIcon")));
    auto* Texture = Row ? Row->Icon.LoadSynchronous() : nullptr;
    if (PanelKind == TEXT("Trainer"))
    {
        const TCHAR* Art = Id == TEXT("Health") ? TEXT("MaxHealth") : Id == TEXT("Strength") ? TEXT("Strength") : TEXT("Endurance");
        Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/KapsWorld/UI/Art/T_%s.T_%s"), Art, Art));
    }
    if (Texture) Icon->SetBrushFromTexture(Texture);
    Icon->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    FString Details;
    if (Row)
    {
        const bool Equipped = (Loot->GetActiveSword()==Id || (Loot->OwnsBow() && Loot->EquippedBow()==Id));
        const float Damage = Loot->GetWeaponDamage(Id);
        Details = FString::Printf(TEXT("%s%s\nУрон: %.0f\nКупить: %d   Продать: %d\nСеребро: %d"),
            *Row->DisplayName.ToString(), Equipped ? TEXT(" · экипировано") : TEXT(""),Damage, Row->Price, Loot->GetSellPrice(Id), Loot->GetSilver());
    }
    else Details = FString::Printf(TEXT("%s\n%s\nЦена: %d   Серебро: %d"), *Selected,
        Index==0 ? TEXT("+5 к урону оружия") : Index==1 ? TEXT("+10 к максимуму HP") : TEXT("−5% базового расхода сытости"), PanelPrice, Loot->GetSilver());
    CastChecked<UTextBlock>(GetWidgetFromName(TEXT("Details")))->SetText(FText::FromString(Details));
}

void UKapsDemoWidget::PanelPrimary()
{
    const int32 I = CastChecked<UComboBoxString>(GetWidgetFromName(TEXT("Choices")))->GetSelectedIndex();
    if (!PanelIds.IsValidIndex(I)) return;
    const FName Id = PanelIds[I];
    auto* Loot = GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
    auto* Flow = GetWorld()->GetSubsystem<UKapsDemoFlow>();
    auto* Player = Cast<ACharacter>(GetOwningPlayerPawn());
    if (!Player) return;
    bool Success = false;
    FString Message;
    if (PanelKind == TEXT("Inventory"))
    {
        Success = Loot->EquipItem(Id);
        if (Success) UKapsCheckpointSubsystem::EquipPlayerSlot(*Player, Loot->IsBow(Id) ? 1 : 0);
        Message = TEXT("Экипировано: ") + Loot->GetSwordName(Id).ToString();
    }
    else if (PanelKind == TEXT("Smith"))
    {
        Success = Loot->BuySword(Id);
        Message = FString::Printf(TEXT("Вы купили: %s. Урон: %.0f"),*Loot->GetSwordName(Id).ToString(),Loot->GetWeaponDamage(Id));
    }
    else if (Id == TEXT("Strength"))
    {
        const int32 Old = Loot->GetLootState().AttackTraining * 5;
        Success = Loot->BuyAttackTraining(PanelPrice);
        Message = FString::Printf(TEXT("Прибавка к силе: %d → %d"),Old,Old+5);
    }
    else if (Id == TEXT("Endurance"))
    {
        const int32 Old = Loot->GetLootState().EnduranceTraining;
        Success = Loot->BuyEndurance(PanelPrice);
        Message = FString::Printf(TEXT("Выносливость: %d → %d"),Old,Old+1);
    }
    else if (Id == TEXT("Health"))
    {
        TInlineComponentArray<UActorComponent*> Components(Player);
        for (auto* C : Components)
        {
            if (!C->GetClass()->GetName().Contains(TEXT("BPC_Attributes"))) continue;
            auto* P = FindFProperty<FNumericProperty>(C->GetClass(),TEXT("MaxHealth"));
            if (P && P->IsFloatingPoint() && Loot->TrySpendSilver(PanelPrice))
            {
                void* Value=P->ContainerPtrToValuePtr<void>(C);
                const double Old=P->GetFloatingPointPropertyValue(Value);
                P->SetFloatingPointPropertyValue(Value,Old+10);
                Message=FString::Printf(TEXT("Максимальное здоровье: %.0f → %.0f"),Old,Old+10);
                Success=true;
            }
            break;
        }
    }
    if (Success) Flow->RefreshPlayerHUD();
    if (!Success) Message=TEXT("Недоступно · проверьте серебро, снаряжение и уровень");
    CastChecked<UTextBlock>(GetWidgetFromName(TEXT("Result")))->SetText(FText::FromString(Message));
    if (Success) Flow->NotifyPickup(FText::FromString(Message), PanelKind == TEXT("Trainer") ? FName(Id == TEXT("Health") ? TEXT("Heart") : Id == TEXT("Strength") ? TEXT("Sword1") : TEXT("Backpack")) : Id);
    RefreshItemPanel(Id);
}

void UKapsDemoWidget::PanelSell()
{
    const int32 I=CastChecked<UComboBoxString>(GetWidgetFromName(TEXT("Choices")))->GetSelectedIndex();
    if (PanelKind != TEXT("Smith") || !PanelIds.IsValidIndex(I)) return;
    const FName Id=PanelIds[I];
    auto* Loot=GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
    const bool Success=Loot->SellSword(Id);
    if (Success && Loot->IsBow(Id) && !Loot->OwnsBow())
        if (auto* Player=Cast<ACharacter>(GetOwningPlayerPawn())) UKapsCheckpointSubsystem::EquipPlayerSlot(*Player,0);
    if (Success) GetWorld()->GetSubsystem<UKapsDemoFlow>()->RefreshPlayerHUD();
    FText Message=FText::FromString(Success ? TEXT("Продано: ")+Loot->GetSwordName(Id).ToString() : TEXT("Этого предмета нет для продажи"));
    CastChecked<UTextBlock>(GetWidgetFromName(TEXT("Result")))->SetText(Message);
    if (Success) GetWorld()->GetSubsystem<UKapsDemoFlow>()->NotifyPickup(Message);
    RefreshItemPanel(Id);
}

void UKapsDemoWidget::PanelClose() { GetWorld()->GetSubsystem<UKapsDemoFlow>()->CloseItemPanel(); }

void UKapsDemoWidget::ShowPickup(const FText& Message, FName Icon)
{
    if (auto* L = Cast<UTextBlock>(GetWidgetFromName(TEXT("LootText"))))
    {
        if (NoticeEnd > 0) { PendingNotices.Emplace(Message,Icon); return; }
        if (auto* Plate=GetWidgetFromName(TEXT("NoticePlate"))) Plate->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (auto* Image=Cast<UImage>(GetWidgetFromName(TEXT("NoticeIcon"))))
        {
            const auto* Row=GetGameInstance()->GetSubsystem<UKapsLootSubsystem>()->FindSword(Icon);
            UTexture2D* Tex=Row ? Row->Icon.LoadSynchronous() : nullptr;
            if (!Tex && (Icon == TEXT("Coin") || Icon == TEXT("Silver")))
                Tex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/KapsWorld/UI/Art/T_SilverCoins.T_SilverCoins"));
            if (!Tex) Tex=LoadObject<UTexture2D>(nullptr,*(TEXT("/Game/KapsWorld/UI/Art/T_")+Icon.ToString()));
            Image->SetVisibility(Tex ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
            if (Tex) Image->SetBrushFromTexture(Tex);
        }
        L->SetText(Message);
        NoticeEnd = GetWorld()->GetTimeSeconds() + 3;
    }
}

void UKapsDemoWidget::RefreshPrompt()
{
    APawn* Player = GetOwningPlayerPawn();
    if (!Player || !ExitPrompt) return;
    if (!bTargetsCached)
    {
        for (TActorIterator<AActor> It(GetWorld()); It; ++It)
        {
            FString Type = It->GetClass()->GetName();
            if (Type.StartsWith(TEXT("BP_GuildQuestNPC")) || Type.StartsWith(TEXT("BP_FallenTraveler")) ||
                It->IsA<AKapsTavernStation>() || It->IsA<AKapsLootChest>())
                PromptActors.Add(*It);
        }
        bTargetsCached = true;
    }
    FText Prompt;
    double Best = FMath::Square(165.0);
    for (const auto& Entry : PromptActors)
    {
        AActor* A = Entry.Get();
        if (!A) continue;
        double Distance = FVector::DistSquared(A->GetActorLocation(), Player->GetActorLocation());
        if (Distance > Best) continue;
        FText Candidate;
        if (auto* Chest = Cast<AKapsLootChest>(A))
        {
            if (Chest->CanCollect(Player)) Candidate = FText::FromString(TEXT("E — забрать всё"));
        }
        else if (A->GetClass()->GetName().StartsWith(TEXT("BP_GuildQuestNPC")))
            Candidate = FText::FromString(TEXT("E — поговорить · Гильдия"));
        else if (auto* T = A->FindComponentByClass<UTextRenderComponent>(); T && T->IsVisible())
            Candidate = T->Text;
        if (!Candidate.IsEmpty()) { Prompt = Candidate; Best = Distance; }
    }
    FString Caption=Prompt.ToString();
    const bool bInteract=Caption.RemoveFromStart(TEXT("E — "));
    for (FName Name : {FName(TEXT("InteractFrame")),FName(TEXT("InteractKey"))})
        if (auto* Key=GetWidgetFromName(Name)) Key->SetVisibility(bInteract ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (bInteract) Prompt=FText::FromString(Caption);
    if (!ExitPrompt->GetText().EqualTo(Prompt)) ExitPrompt->SetText(Prompt);
    if (NoticeEnd > 0 && GetWorld()->GetTimeSeconds() >= NoticeEnd)
    {
        CastChecked<UTextBlock>(GetWidgetFromName(TEXT("LootText")))->SetText(FText::GetEmpty());
        NoticeEnd = 0;
        for (FName Name : {FName(TEXT("NoticePlate")), FName(TEXT("NoticeIcon"))})
            if (auto* Piece=GetWidgetFromName(Name)) Piece->SetVisibility(ESlateVisibility::Collapsed);
        if (!PendingNotices.IsEmpty())
        {
            auto Next = PendingNotices[0];
            PendingNotices.RemoveAt(0);
            ShowPickup(Next.Key, Next.Value);
        }
    }
}

void UKapsDemoWidget::RefreshVitals()
{
	if (UKapsDemoFlow* F = GetWorld()->GetSubsystem<UKapsDemoFlow>(); F && HealthLabel)
	{
		const bool bFirstRefresh = DisplayedMaxHealth < 0.0f;
		if (DisplayedHealth != F->Health || DisplayedMaxHealth != F->MaxHealth)
		{
			DisplayedHealth = F->Health;
			DisplayedMaxHealth = F->MaxHealth;
			HealthLabel->SetText(FText::FromString(FString::Printf(TEXT("HP  %d / %d"),
				FMath::CeilToInt(F->Health), FMath::CeilToInt(F->MaxHealth))));
			HealthBar->SetPercent(F->MaxHealth > 0 ? FMath::Clamp(F->Health / F->MaxHealth, 0.0f, 1.0f) : 0.0f);
            SetStatusFill(TEXT("HealthGradient"),HealthBar->GetPercent());
            RefreshNeeds();
		}
		if (DisplayedControls != F->WeaponHints)
		{
			DisplayedControls = F->WeaponHints;
			Controls->SetText(FText::FromString(DisplayedControls));
		}
		for (const auto& Entry : {TPair<FName,FString>(TEXT("BowSlot"),F->BowHint), TPair<FName,FString>(TEXT("PotionSlot"),F->PotionHint)})
        {
            if (auto* L = Cast<UTextBlock>(GetWidgetFromName(Entry.Key)); L && L->GetText().ToString() != Entry.Value)
                L->SetText(FText::FromString(Entry.Value));
        }
        auto* Loot = GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
        const int32 Count = Loot->GetPotionCount();
        if (Count != DisplayedPotions)
        {
            DisplayedPotions = Count;
            for (FName Name : {FName(TEXT("PotionIcon")),FName(TEXT("PotionFrame")),FName(TEXT("PotionKey")),FName(TEXT("PotionSlot"))})
                if (auto* Item = GetWidgetFromName(Name)) Item->SetVisibility(Count > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
        auto UpdateIcon = [this,Loot](FName Name, FName Id, FName& Previous)
        {
            if (Previous == Id) return;
            Previous = Id;
            if (auto* Image=Cast<UImage>(GetWidgetFromName(Name)))
            {
                Image->SetVisibility(Id.IsNone() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
                if (const auto* Row=Loot->FindSword(Id))
                    if (auto* Texture=Row->Icon.LoadSynchronous()) Image->SetBrushFromTexture(Texture);
            }
        };
        UpdateIcon(TEXT("SwordIcon"),Loot->GetActiveSword(),DisplayedSword);
        UpdateIcon(TEXT("BowIcon"),Loot->OwnsBow() ? Loot->EquippedBow() : NAME_None,DisplayedBow);
        if (bFirstRefresh || bDisplayedNearExit != F->bNearExit)
		{
			bDisplayedNearExit = F->bNearExit;
			ExitPrompt->SetText(FText::FromString(F->bLegacyDungeon
				? (F->bNearExit ? TEXT("[ E ] Выйти из подземелья") : TEXT("Цель: найти выход"))
				: TEXT("Цель: найдите два ключа и эликсир")));
		}
	}

	RefreshPrompt();
    RefreshQuestTracker();
	if (ProgressLabel)
	{
		UGameInstance* GameInstance = GetGameInstance();
		const UKapsDungeonDaySubsystem* DungeonDay = UGameInstance::GetSubsystem<UKapsDungeonDaySubsystem>(GameInstance);
		const UKapsLootSubsystem* Loot = UGameInstance::GetSubsystem<UKapsLootSubsystem>(GameInstance);
		const int32 Day = DungeonDay ? DungeonDay->GetDay() : 1;
		const int32 Silver = Loot ? Loot->GetSilver() : 0;
		if (Day != DisplayedDay || Silver != DisplayedSilver)
		{
			DisplayedDay = Day;
			DisplayedSilver = Silver;
			if (auto* SilverText = Cast<UTextBlock>(GetWidgetFromName(TEXT("SilverText"))))
            {
                ProgressLabel->SetText(FText::AsNumber(Day));
                SilverText->SetText(FText::AsNumber(Silver));
            }
            else ProgressLabel->SetText(FText::Format(
				NSLOCTEXT("KapsDemo", "DayAndSilver", "День {0} · Серебро: {1}"),
				FText::AsNumber(Day), FText::AsNumber(Silver)));
		}
	}
}

void UKapsDemoWidget::RefreshNeeds()
{
	const UKapsNeedsSubsystem* Needs = UGameInstance::GetSubsystem<UKapsNeedsSubsystem>(GetGameInstance());
	if (!SatietyBar || !SleepinessBar || !Needs)
	{
		return;
	}
    const FKapsNeedsState State = Needs->GetNeedsState();
    if (auto* Widget = Cast<UKapsWarningWidget>(GetWidgetFromName(TEXT("VitalWarnings"))))
        if (auto* Flow = GetWorld()->GetSubsystem<UKapsDemoFlow>(); Flow && Flow->MaxHealth > 0)
            Widget->UpdateVitals(Flow->Health / Flow->MaxHealth,State.Satiety,State.Fatigue);
    if (DisplayedSatiety != State.Satiety)
	{
		DisplayedSatiety = State.Satiety;
		SatietyBar->SetPercent(State.Satiety / 100.0f);
        SetStatusFill(TEXT("SatietyGradient"),SatietyBar->GetPercent());
		SatietyLabel->SetText(FText::FromString(FString::Printf(TEXT("Сытость  %.0f / 100%s"),
			State.Satiety, Needs->IsSatietyLow() ? TEXT(" · поешь") : TEXT(""))));
	}
	if (DisplayedFatigue != State.Fatigue)
	{
		DisplayedFatigue = State.Fatigue;
		SleepinessBar->SetPercent(State.Fatigue / 100.0f);
        SetStatusFill(TEXT("SleepinessGradient"),SleepinessBar->GetPercent());
		SleepinessLabel->SetText(FText::FromString(FString::Printf(TEXT("Сонливость  %.0f / 100%s"),
			State.Fatigue, Needs->IsSleepinessHigh() ? TEXT("\nПора спать") : TEXT(""))));
	}
}

void UKapsDemoWidget::SetAttackFeedback(const FText& Message)
{
	if (!AttackFeedback || AttackFeedback->GetText().EqualTo(Message))
	{
		return;
	}
	AttackFeedback->SetText(Message);
	AttackFeedback->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}
FReply UKapsDemoWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	UKapsDemoFlow* F = GetWorld()->GetSubsystem<UKapsDemoFlow>();
	if (F && !PanelKind.IsNone() && (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::I)) { PanelClose(); return FReply::Handled(); }
	if (F && Event.GetKey() == EKeys::Escape && F->Screen == EKapsDemoScreen::Pause) { F->Resume(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(Geometry, Event);
}
void UKapsDemoWidget::PlayClicked() { GetWorld()->GetSubsystem<UKapsDemoFlow>()->Play(); }
void UKapsDemoWidget::ContinueClicked()
{
	if (!GetWorld()->GetSubsystem<UKapsDemoFlow>()->Continue() && LoadStatus)
	{
		LoadStatus->SetText(NSLOCTEXT("KapsDemo", "CheckpointLoadFailed", "Не удалось загрузить сохранение."));
	}
}
void UKapsDemoWidget::MenuClicked() { GetWorld()->GetSubsystem<UKapsDemoFlow>()->Menu(); }
void UKapsDemoWidget::QuitClicked() { GetWorld()->GetSubsystem<UKapsDemoFlow>()->Quit(); }
void UKapsDemoWidget::ResumeClicked() { GetWorld()->GetSubsystem<UKapsDemoFlow>()->Resume(); }
