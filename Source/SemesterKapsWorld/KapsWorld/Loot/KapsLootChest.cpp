#include "KapsWorld/Loot/KapsLootChest.h"

#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "KapsWorld/UI/KapsDemoFlow.h"
#include "UObject/ConstructorHelpers.h"

AKapsLootChest::AKapsLootChest()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(GetRootComponent());
	InteractionSphere->InitSphereRadius(105.0f);
	InteractionSphere->SetRelativeLocation(FVector(0, 0, 25));
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionSphere->SetGenerateOverlapEvents(true);

	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
	BaseMesh->SetupAttachment(GetRootComponent());
	BaseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BaseMesh->SetRelativeLocation(FVector(0, 0, 14));
	BaseMesh->SetRelativeScale3D(FVector(0.64, 0.42, 0.28));

	LidPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LidPivot"));
	LidPivot->SetupAttachment(GetRootComponent());
	LidPivot->SetRelativeLocation(FVector(0, -21, 28));

	LidMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LidMesh"));
	LidMesh->SetupAttachment(LidPivot);
	LidMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LidMesh->SetRelativeLocation(FVector(0, 21, 4));
	LidMesh->SetRelativeScale3D(FVector(0.68, 0.46, 0.08));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		BaseMesh->SetStaticMesh(CubeMesh.Object);
		LidMesh->SetStaticMesh(CubeMesh.Object);
	}
}

void AKapsLootChest::BeginPlay()
{
	Super::BeginPlay();
	if (UKapsLootSubsystem* Loot = UGameInstance::GetSubsystem<UKapsLootSubsystem>(GetGameInstance()))
	{
		Loot->OnLootChanged.AddDynamic(this, &AKapsLootChest::RefreshOpenState);
		RefreshOpenState();
	}
}

void AKapsLootChest::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UKapsLootSubsystem* Loot = UGameInstance::GetSubsystem<UKapsLootSubsystem>(GetGameInstance()))
	{
		Loot->OnLootChanged.RemoveDynamic(this, &AKapsLootChest::RefreshOpenState);
	}
	Super::EndPlay(EndPlayReason);
}

void AKapsLootChest::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);
	if (const APawn* Pawn = Cast<APawn>(OtherActor); bOpenOnOverlap && Pawn && Pawn->IsPlayerControlled() && !bIsOpen)
	{
		bIsOpen = true;
		LidPivot->SetRelativeRotation(FRotator(0, 0, -70));
		OnOpenStateChanged(true);
	}
}

bool AKapsLootChest::CanCollect(APawn* Pawn) const
{
	const auto* Loot = UGameInstance::GetSubsystem<UKapsLootSubsystem>(GetGameInstance());
	return Pawn && Loot && !Loot->IsChestOpened(ChestId) && InteractionSphere->IsOverlappingActor(Pawn);
}

bool AKapsLootChest::TryOpen(APawn* InteractingPawn)
{
	if (!HasAuthority() || !IsValid(InteractingPawn) || !InteractingPawn->IsPlayerControlled() ||
		!InteractionSphere->IsOverlappingActor(InteractingPawn))
	{
		return false;
	}

	UKapsLootSubsystem* Loot = UGameInstance::GetSubsystem<UKapsLootSubsystem>(GetGameInstance());
	const bool bNewWeapon = Loot && !WeaponReward.IsNone() && !Loot->GetWeaponIds().Contains(WeaponReward);
	if (!Loot || !Loot->TryClaimChest(ChestId, SilverReward, WeaponReward)) return false;
    if (auto* HUD = GetWorld()->GetSubsystem<UKapsDemoFlow>())
    {
        if (SilverReward > 0) HUD->NotifyPickup(FText::Format(FText::FromString(TEXT("Вы подобрали серебро: {0}")), FText::AsNumber(SilverReward)), TEXT("Coin"));
        if (bNewWeapon) HUD->NotifyPickup(FText::FromString(FString::Printf(TEXT("Вы подобрали: %s. Урон: %.0f"), *Loot->GetSwordName(WeaponReward).ToString(), Loot->GetWeaponDamage(WeaponReward))), WeaponReward);
    }
    return true;
}

void AKapsLootChest::RefreshOpenState()
{
	const UKapsLootSubsystem* Loot = UGameInstance::GetSubsystem<UKapsLootSubsystem>(GetGameInstance());
	const bool bOpen = Loot && Loot->IsChestOpened(ChestId);
	if (!bOpen || bIsOpen)
	{
		return;
	}

	bIsOpen = bOpen;
	LidPivot->SetRelativeRotation(bIsOpen ? FRotator(0, 0, -70) : FRotator::ZeroRotator);
	OnOpenStateChanged(bIsOpen);
}
