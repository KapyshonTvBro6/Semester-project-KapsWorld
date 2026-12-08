#include "KapsWorld/Dungeon/KapsDungeonKeyPickup.h"
#include "KapsWorld/UI/KapsDemoFlow.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InputComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "KapsWorld/Dungeon/KapsDungeonDaySubsystem.h"
#include "KapsWorld/Dungeon/KapsDungeonEnemySpawn.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "KapsDungeonKeyPickup"

AKapsDungeonKeyPickup::AKapsDungeonKeyPickup()
{
	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	SetRootComponent(InteractionSphere);
	InteractionSphere->InitSphereRadius(110.0f);
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionSphere->SetGenerateOverlapEvents(true);

	KeyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KeyMesh"));
	KeyMesh->SetupAttachment(GetRootComponent());
	KeyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	KeyMesh->SetRelativeLocation(FVector(0, 0, 16));
	KeyMesh->SetRelativeScale3D(FVector(0.28, 0.1, 0.08));
	KeyMesh->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> KeyShape(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (KeyShape.Succeeded())
	{
		KeyMesh->SetStaticMesh(KeyShape.Object);
	}

	SearchPrompt = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SearchPrompt"));
	SearchPrompt->SetupAttachment(GetRootComponent());
	SearchPrompt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SearchPrompt->SetRelativeLocation(FVector(0, 0, 95));
	SearchPrompt->SetHorizontalAlignment(EHTA_Center);
	SearchPrompt->SetWorldSize(18.0f);
	SearchPrompt->SetText(LOCTEXT("SearchCorpse", "E — обыскать"));
	SearchPrompt->SetVisibility(false);
}

void AKapsDungeonKeyPickup::BeginPlay()
{
	Super::BeginPlay();
	if (UKapsDungeonKeySubsystem* Keys = UGameInstance::GetSubsystem<UKapsDungeonKeySubsystem>(GetGameInstance()))
	{
		Keys->OnKeysChanged.AddDynamic(this, &AKapsDungeonKeyPickup::RefreshPickup);
	}

	if (KeyType == EKapsDungeonKey::Boss && IsValid(BossSpawn))
	{
		BossSpawn->OnEnemyDefeated.AddDynamic(this, &AKapsDungeonKeyPickup::HandleBossDefeated);
		if (UKapsDungeonDaySubsystem* Day = UGameInstance::GetSubsystem<UKapsDungeonDaySubsystem>(GetGameInstance()))
		{
			Day->OnDungeonDayUpdated.AddDynamic(this, &AKapsDungeonKeyPickup::HandleDayUpdated);
		}
	}
	RefreshPickup();
}

void AKapsDungeonKeyPickup::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UKapsDungeonKeySubsystem* Keys = UGameInstance::GetSubsystem<UKapsDungeonKeySubsystem>(GetGameInstance()))
	{
		Keys->OnKeysChanged.RemoveDynamic(this, &AKapsDungeonKeyPickup::RefreshPickup);
	}
	if (IsValid(BossSpawn))
	{
		BossSpawn->OnEnemyDefeated.RemoveDynamic(this, &AKapsDungeonKeyPickup::HandleBossDefeated);
	}
	if (UKapsDungeonDaySubsystem* Day = UGameInstance::GetSubsystem<UKapsDungeonDaySubsystem>(GetGameInstance()))
	{
		Day->OnDungeonDayUpdated.RemoveDynamic(this, &AKapsDungeonKeyPickup::HandleDayUpdated);
	}
	StopSearchInput();
	Super::EndPlay(EndPlayReason);
}

void AKapsDungeonKeyPickup::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);
	APawn* Pawn = Cast<APawn>(OtherActor);
	if (!bAvailable || !IsValid(Pawn) || !Pawn->IsPlayerControlled())
	{
		return;
	}
	if (KeyType == EKapsDungeonKey::Boss)
	{
		TryCollect(Pawn);
		return;
	}

	APlayerController* Controller = Cast<APlayerController>(Pawn->GetController());
	if (!Controller || !Controller->IsLocalController())
	{
		return;
	}
	SearchPawn = Pawn;
	EnableInput(Controller);
	if (InputComponent && !bSearchInputBound)
	{
		FInputKeyBinding& Binding = InputComponent->BindKey(EKeys::E, IE_Pressed, this,
			&AKapsDungeonKeyPickup::HandleSearchPressed);
		Binding.bConsumeInput = false;
		bSearchInputBound = true;
	}
	if (const APlayerCameraManager* Camera = Controller->PlayerCameraManager)
	{
		const FRotationMatrix CameraRotation(Camera->GetCameraRotation());
		SearchPrompt->SetWorldRotation(FRotationMatrix::MakeFromXZ(
			-CameraRotation.GetUnitAxis(EAxis::X), CameraRotation.GetUnitAxis(EAxis::Z)).Rotator());
	}
	SearchPrompt->SetVisibility(true);
}

void AKapsDungeonKeyPickup::NotifyActorEndOverlap(AActor* OtherActor)
{
	Super::NotifyActorEndOverlap(OtherActor);
	if (OtherActor == SearchPawn.Get())
	{
		StopSearchInput();
	}
}

bool AKapsDungeonKeyPickup::TryCollect(APawn* InteractingPawn)
{
	if (!HasAuthority() || !bAvailable || !IsValid(InteractingPawn) || !InteractingPawn->IsPlayerControlled() ||
		!InteractionSphere->IsOverlappingActor(InteractingPawn))
	{
		return false;
	}

	UKapsDungeonKeySubsystem* Keys = UGameInstance::GetSubsystem<UKapsDungeonKeySubsystem>(GetGameInstance());
	if (!Keys || !Keys->TryGrantKey(KeyType)) return false;
	if (auto* Flow = GetWorld()->GetSubsystem<UKapsDemoFlow>()) Flow->NotifyPickup(FText::FromString(KeyType == EKapsDungeonKey::Boss ? TEXT("Получен ключ босса") : TEXT("Получен ключ путника")));
	return true;
}

void AKapsDungeonKeyPickup::RefreshPickup()
{
	const UKapsDungeonKeySubsystem* Keys = UGameInstance::GetSubsystem<UKapsDungeonKeySubsystem>(GetGameInstance());
	const UKapsDungeonDaySubsystem* Day = UGameInstance::GetSubsystem<UKapsDungeonDaySubsystem>(GetGameInstance());
	const bool bSourceReady = KeyType == EKapsDungeonKey::Corpse ||
		(IsValid(BossSpawn) && Day && Day->IsEnemyDefeated(BossSpawn->SpawnId, true));

	bAvailable = Keys && !Keys->HasKey(KeyType) && bSourceReady;
	KeyMesh->SetVisibility(bAvailable);
	if (!bAvailable)
	{
		StopSearchInput();
	}
	InteractionSphere->SetCollisionEnabled(bAvailable ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void AKapsDungeonKeyPickup::HandleBossDefeated(AKapsDungeonEnemySpawn*, AKapsEnemyBase*)
{
	RefreshPickup();
}

void AKapsDungeonKeyPickup::HandleDayUpdated(int32)
{
	RefreshPickup();
}

void AKapsDungeonKeyPickup::HandleSearchPressed()
{
	TryCollect(SearchPawn.Get());
}

void AKapsDungeonKeyPickup::StopSearchInput()
{
	if (InputComponent)
	{
		DisableInput(nullptr);
	}
	SearchPawn.Reset();
	SearchPrompt->SetVisibility(false);
}

#undef LOCTEXT_NAMESPACE
