#include "KapsWorld/Dungeon/KapsCombatDoor.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "UObject/ConstructorHelpers.h"

AKapsCombatDoor::AKapsCombatDoor()
{
	Barrier = CreateDefaultSubobject<UBoxComponent>(TEXT("Barrier"));
	SetRootComponent(Barrier);
	Barrier->InitBoxExtent(FVector(100.0, 15.0, 120.0));
	Barrier->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Barrier->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Barrier->SetGenerateOverlapEvents(false);
	Barrier->SetCanEverAffectNavigation(false);

	DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
	DoorMesh->SetupAttachment(Barrier);
	DoorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DoorMesh->SetGenerateOverlapEvents(false);
	DoorMesh->SetCanEverAffectNavigation(false);
	DoorMesh->SetVisibility(false);
	DoorMesh->SetRelativeScale3D(FVector(2.0, 0.3, 2.4));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		DoorMesh->SetStaticMesh(Cube.Object);
	}
}

void AKapsCombatDoor::SetCombatLocked(bool bLocked)
{
	if (bCombatLocked == bLocked)
	{
		return;
	}

	bCombatLocked = bLocked;
	Barrier->SetCollisionEnabled(bLocked ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	DoorMesh->SetVisibility(bLocked);
	OnDoorLockChanged.Broadcast(bLocked);
}
