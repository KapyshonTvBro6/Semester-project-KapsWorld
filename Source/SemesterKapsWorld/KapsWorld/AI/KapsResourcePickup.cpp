#include "KapsWorld/AI/KapsResourcePickup.h"
#include "KapsWorld/UI/KapsDemoFlow.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "UObject/ConstructorHelpers.h"

AKapsResourcePickup::AKapsResourcePickup()
{
	PrimaryActorTick.bCanEverTick = false;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(55.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Overlap);
	RootComponent = Collision;

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(Collision);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualMesh->SetRelativeScale3D(FVector(0.25f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(
		TEXT("/Engine/BasicShapes/Cube.Cube")
	);

	if (CubeMesh.Succeeded())
	{
		VisualMesh->SetStaticMesh(CubeMesh.Object);
	}
}

void AKapsResourcePickup::InitializePickup(FName InResourceId, int32 InAmount)
{
	ResourceId = InResourceId;
	Amount = FMath::Max(1, InAmount);

	// Legacy callers may configure the pickup after its overlap has fired.
	if (HasActorBegunPlay())
	{
		TArray<AActor*> OverlappingPawns;
		Collision->GetOverlappingActors(OverlappingPawns, APawn::StaticClass());
		for (AActor* Pawn : OverlappingPawns)
		{
			TryCollect(Pawn);
			if (bCollected)
			{
				break;
			}
		}
	}
}

void AKapsResourcePickup::NotifyActorBeginOverlap(AActor* OtherActor)
{
	TryCollect(OtherActor);
}

void AKapsResourcePickup::TryCollect(AActor* OtherActor)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (bCollected || ResourceId.IsNone() || !HasAuthority() || !IsValid(Pawn) || !Pawn->IsPlayerControlled())
	{
		return;
	}

	static const FName SilverId(TEXT("Silver"));
	const bool bSilver = ResourceId == SilverId;
	FString WeaponIdText = ResourceId.ToString();
	const bool bWeapon = WeaponIdText.RemoveFromStart(TEXT("Weapon."), ESearchCase::IgnoreCase);
	const FName WeaponId = bWeapon ? FName(*WeaponIdText) : NAME_None;
	UKapsLootSubsystem* Loot = UGameInstance::GetSubsystem<UKapsLootSubsystem>(GetGameInstance());

	bCollected = true;
	if ((bSilver && (!Loot || !Loot->GrantSilver(Amount))) || (bWeapon && (!Loot || WeaponId.IsNone())))
	{
		bCollected = false;
		return;
	}
	if (!bSilver && !bWeapon && (!Loot || !Loot->GrantResource(ResourceId, Amount)))
    {
        bCollected = false;
        return;
    }
    bool bNewWeapon = false;
    if (bWeapon)
	{
		// Taking another copy of a known weapon consumes the drop without adding a duplicate ID.
		bNewWeapon = Loot->AddWeapon(WeaponId);
	}

    if (auto* Flow = GetWorld()->GetSubsystem<UKapsDemoFlow>(); Flow && (!bWeapon || bNewWeapon))
    {
        FText Message = bWeapon ? FText::FromString(FString::Printf(TEXT("Вы подобрали: %s. Урон: %.0f"), *Loot->GetSwordName(WeaponId).ToString(),Loot->GetWeaponDamage(WeaponId))) :
            FText::Format(FText::FromString(TEXT("Вы подобрали: {0} ×{1}")), bSilver ? FText::FromString(TEXT("серебро")) : FText::FromName(ResourceId), FText::AsNumber(Amount));
        Flow->NotifyPickup(Message,bWeapon ? WeaponId : FName(bSilver ? TEXT("Coin") : TEXT("Backpack")));
    }
	OnResourceCollected.Broadcast(ResourceId, Amount);
	Destroy();
}
