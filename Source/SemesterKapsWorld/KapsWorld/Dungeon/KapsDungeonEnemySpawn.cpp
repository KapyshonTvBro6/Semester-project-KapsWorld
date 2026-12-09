#include "KapsWorld/Dungeon/KapsDungeonEnemySpawn.h"

#include "Components/ArrowComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "KapsWorld/AI/KapsBossEnemy.h"
#include "KapsWorld/AI/KapsEnemyBase.h"
#include "KapsWorld/Dungeon/KapsDungeonDaySubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogKapsDungeonSpawn, Log, All);

AKapsDungeonEnemySpawn::AKapsDungeonEnemySpawn()
{
	UArrowComponent* Marker = CreateDefaultSubobject<UArrowComponent>(TEXT("SpawnLocation"));
	SetRootComponent(Marker);
	Marker->SetHiddenInGame(true);
	Marker->ArrowSize = 2.5f;
	Marker->ArrowColor = FColor(245, 160, 45);
}

void AKapsDungeonEnemySpawn::BeginPlay()
{
	Super::BeginPlay();

    if (!Profile.IsNull())
        if (const auto* Row=Profile.GetRow<FKapsEnemyRow>(TEXT("Spawn profile")); Row && Row->EnemyClass) EnemyClass=Row->EnemyClass;
    DaySubsystem = UGameInstance::GetSubsystem<UKapsDungeonDaySubsystem>(GetGameInstance());
	if (!DaySubsystem || !EnemyClass)
	{
		UE_LOG(LogKapsDungeonSpawn, Warning, TEXT("%s requires a dungeon day subsystem and an enemy class."), *GetPathName());
		return;
	}

	bSpawnRegistered = DaySubsystem->RegisterSpawn(SpawnId, this);
	if (!bSpawnRegistered)
	{
		UE_LOG(LogKapsDungeonSpawn, Warning, TEXT("%s has a missing or duplicate SpawnId: %s."),
			*GetPathName(), *SpawnId.ToString());
		return;
	}

	DaySubsystem->OnDungeonDayUpdated.AddDynamic(this, &AKapsDungeonEnemySpawn::RefreshEnemy);
	RefreshEnemy(DaySubsystem->GetDay());
}

void AKapsDungeonEnemySpawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bSpawnRegistered && DaySubsystem)
	{
		DaySubsystem->OnDungeonDayUpdated.RemoveDynamic(this, &AKapsDungeonEnemySpawn::RefreshEnemy);
		DaySubsystem->UnregisterSpawn(SpawnId, this);
	}

	if (EndPlayReason == EEndPlayReason::RemovedFromWorld || EndPlayReason == EEndPlayReason::Destroyed)
	{
		RemoveActiveEnemy();
	}

	Super::EndPlay(EndPlayReason);
}

AKapsEnemyBase* AKapsDungeonEnemySpawn::GetActiveEnemy() const
{
	return IsAliveForEncounter() ? ActiveEnemy.Get() : nullptr;
}

bool AKapsDungeonEnemySpawn::IsAliveForEncounter() const
{
	return IsValid(ActiveEnemy) && !ActiveEnemy->IsDead() && !ActiveEnemy->IsActorBeingDestroyed();
}

bool AKapsDungeonEnemySpawn::CountsAsBoss() const
{
	return bIsBoss || (EnemyClass && EnemyClass->IsChildOf(AKapsBossEnemy::StaticClass()));
}

void AKapsDungeonEnemySpawn::RefreshEnemy(int32)
{
	if (DaySubsystem->IsEnemyDefeated(SpawnId, CountsAsBoss()))
	{
		if (IsValid(ActiveEnemy))
		{
			RemoveActiveEnemy();
			OnActiveEnemyChanged.Broadcast(this, nullptr);
		}
		return;
	}

	if (IsAliveForEncounter())
	{
		return;
	}

	FActorSpawnParameters Parameters;
	Parameters.OverrideLevel = GetLevel();
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ActiveEnemy = GetWorld()->SpawnActor<AKapsEnemyBase>(EnemyClass, GetActorTransform(), Parameters);
	if (IsAliveForEncounter())
	{
        if (!Profile.IsNull())
            if (const auto* Row=Profile.GetRow<FKapsEnemyRow>(TEXT("Spawn profile"))) ActiveEnemy->ApplyProfile(*Row);
        if (bOverrideHealth) ActiveEnemy->OverrideSpawnHealth(HealthOverride);
        else ActiveEnemy->ScaleSpawnHealth(HealthMultiplier);
        if (bOverrideDamage) ActiveEnemy->OverrideSpawnDamage(DamageOverride);
        if (bOverrideLoot) ActiveEnemy->OverrideSpawnLoot(MinSilver, MaxSilver, WeaponReward, WeaponChance);
		ActiveEnemy->OnEnemyDied.AddDynamic(this, &AKapsDungeonEnemySpawn::HandleEnemyDied);
		ActiveEnemy->OnDestroyed.AddDynamic(this, &AKapsDungeonEnemySpawn::HandleEnemyDestroyed);
		OnActiveEnemyChanged.Broadcast(this, ActiveEnemy);
	}
	else
	{
		UE_LOG(LogKapsDungeonSpawn, Warning, TEXT("%s failed to spawn a living enemy."), *GetPathName());
		ActiveEnemy = nullptr;
	}
}

void AKapsDungeonEnemySpawn::HandleEnemyDied(AActor* Enemy)
{
	if (Enemy != ActiveEnemy)
	{
		return;
	}

	AKapsEnemyBase* DefeatedEnemy = ActiveEnemy.Get();
	DefeatedEnemy->OnDestroyed.RemoveDynamic(this, &AKapsDungeonEnemySpawn::HandleEnemyDestroyed);
	ActiveEnemy = nullptr;
	DaySubsystem->RecordDefeat(SpawnId, CountsAsBoss());
	OnActiveEnemyChanged.Broadcast(this, nullptr);
	OnEnemyDefeated.Broadcast(this, DefeatedEnemy);
}

void AKapsDungeonEnemySpawn::HandleEnemyDestroyed(AActor* Enemy)
{
	if (Enemy == ActiveEnemy)
	{
		ActiveEnemy = nullptr;
		OnActiveEnemyChanged.Broadcast(this, nullptr);
	}
}

void AKapsDungeonEnemySpawn::RemoveActiveEnemy()
{
	if (IsValid(ActiveEnemy))
	{
		AKapsEnemyBase* Enemy = ActiveEnemy.Get();
		ActiveEnemy = nullptr;
		Enemy->OnEnemyDied.RemoveDynamic(this, &AKapsDungeonEnemySpawn::HandleEnemyDied);
		Enemy->OnDestroyed.RemoveDynamic(this, &AKapsDungeonEnemySpawn::HandleEnemyDestroyed);
		Enemy->DetachFromControllerPendingDestroy();
		Enemy->Destroy();
	}
}
