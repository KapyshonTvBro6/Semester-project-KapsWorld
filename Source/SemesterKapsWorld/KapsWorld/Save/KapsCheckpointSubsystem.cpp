#include "KapsWorld/Save/KapsCheckpointSubsystem.h"

#include "Components/ActorComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "KapsWorld/Save/KapsCheckpointSave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

namespace
{
	constexpr int32 SaveVersion = 1;

	FName GetMapPackage(const UWorld* World)
	{
		return World ? FName(UWorld::RemovePIEPrefix(World->GetOutermost()->GetName())) : NAME_None;
	}

	UActorComponent* GetPlayerAttributes(const ACharacter& Player)
	{
		TArray<UActorComponent*> Components;
		Player.GetComponents(Components);
		for (UActorComponent* Component : Components)
		{
			if (Component->GetClass()->GetName().Contains(TEXT("BPC_Attributes")))
			{
				return Component;
			}
		}
		return nullptr;
	}

	const FNumericProperty* GetHealthProperty(const UActorComponent& Attributes)
	{
		if (const FNumericProperty* Property = FindFProperty<FNumericProperty>(Attributes.GetClass(), TEXT("CurrentsHealth")))
		{
			return Property;
		}
		return FindFProperty<FNumericProperty>(Attributes.GetClass(), TEXT("CurrentHealth"));
	}

	float ReadStat(const UObject& Object, const FNumericProperty& Property)
	{
		const void* Value = Property.ContainerPtrToValuePtr<void>(&Object);
		return Property.IsFloatingPoint()
			? static_cast<float>(Property.GetFloatingPointPropertyValue(Value))
			: static_cast<float>(Property.GetSignedIntPropertyValue(Value));
	}

	void WriteStat(UObject& Object, const FNumericProperty& Property, float Number)
	{
		void* Value = Property.ContainerPtrToValuePtr<void>(&Object);
		if (Property.IsFloatingPoint())
		{
			Property.SetFloatingPointPropertyValue(Value, Number);
		}
		else
		{
			Property.SetIntPropertyValue(Value, static_cast<int64>(FMath::RoundToInt(Number)));
		}
	}

	void RestoreWeaponSlot(ACharacter& Player, int32 Slot)
	{
		if (Slot < 0)
		{
			return;
		}

		const FArrayProperty* Slots = FindFProperty<FArrayProperty>(Player.GetClass(), TEXT("WeaponClasses"));
		UFunction* Equip = Player.FindFunction(TEXT("EquipWeaponSlot"));
		if (!Slots || !Equip)
		{
			return;
		}
		const FScriptArrayHelper WeaponClasses(Slots, Slots->ContainerPtrToValuePtr<void>(&Player));
		if (Slot >= WeaponClasses.Num())
		{
			return;
		}

		FStructOnScope Parameters(Equip);
		for (TFieldIterator<FNumericProperty> It(Equip); It; ++It)
		{
			if (It->HasAnyPropertyFlags(CPF_Parm) && !It->HasAnyPropertyFlags(CPF_OutParm) && It->IsInteger())
			{
				It->SetIntPropertyValue(It->ContainerPtrToValuePtr<void>(Parameters.GetStructMemory()), static_cast<int64>(Slot));
				Player.ProcessEvent(Equip, Parameters.GetStructMemory());
				return;
			}
		}
	}
}

void UKapsCheckpointSubsystem::EquipPlayerSlot(ACharacter& Player, int32 Slot)
{
    RestoreWeaponSlot(Player, Slot);
}

FString UKapsCheckpointSubsystem::GetSlotName(int32 SlotIndex) const
{
	const UWorld* World = GetGameInstance()->GetWorld();
	const TCHAR* Prefix = World && World->WorldType == EWorldType::PIE
		? TEXT("KapsWorld_Checkpoint_PIE") : TEXT("KapsWorld_Checkpoint");
	return FString::Printf(TEXT("%s_%d"), Prefix, SlotIndex);
}

UKapsCheckpointSave* UKapsCheckpointSubsystem::FindLastCheckpoint(int32& SlotIndex) const
{
	SlotIndex = INDEX_NONE;
	UKapsCheckpointSave* Best = nullptr;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FString Slot = GetSlotName(Index);
		if (!UGameplayStatics::DoesSaveGameExist(Slot, 0))
		{
			continue;
		}

		UKapsCheckpointSave* Saved = Cast<UKapsCheckpointSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
		if (Saved && Saved->Version == SaveVersion && Saved->Revision > 0 &&
			FMath::IsFinite(Saved->Health) && Saved->Health > 0.0f &&
			FMath::IsFinite(Saved->MaxHealth) && Saved->MaxHealth >= Saved->Health &&
			!Saved->RespawnTransform.ContainsNaN() &&
			FPackageName::IsValidLongPackageName(Saved->MapPackage.ToString()) &&
			FPackageName::DoesPackageExist(Saved->MapPackage.ToString()) &&
			(!Best || Saved->Revision > Best->Revision))
		{
			Best = Saved;
			SlotIndex = Index;
		}
	}
	return Best;
}

bool UKapsCheckpointSubsystem::HasCheckpoint() const
{
	int32 SlotIndex;
	return FindLastCheckpoint(SlotIndex) != nullptr;
}

bool UKapsCheckpointSubsystem::TrySleep(ACharacter* Player, const FTransform& RespawnTransform)
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (bCheckpointBusy || !IsValid(Player) || !Player->IsPlayerControlled() || Player->GetWorld() != World ||
		RespawnTransform.ContainsNaN())
	{
		return false;
	}
	TGuardValue<bool> Busy(bCheckpointBusy, true);

	UGameInstance* Game = GetGameInstance();
	UKapsDungeonDaySubsystem* Day = Game->GetSubsystem<UKapsDungeonDaySubsystem>();
	UKapsDungeonKeySubsystem* Keys = Game->GetSubsystem<UKapsDungeonKeySubsystem>();
	UKapsLootSubsystem* Loot = Game->GetSubsystem<UKapsLootSubsystem>();
	UKapsSideQuestSubsystem* Quest = Game->GetSubsystem<UKapsSideQuestSubsystem>();
	UKapsNeedsSubsystem* Needs = Game->GetSubsystem<UKapsNeedsSubsystem>();
	const UActorComponent* Attributes = GetPlayerAttributes(*Player);
	const FNumericProperty* Health = Attributes ? GetHealthProperty(*Attributes) : nullptr;
	const FNumericProperty* MaxHealth = Attributes ? FindFProperty<FNumericProperty>(Attributes->GetClass(), TEXT("MaxHealth")) : nullptr;
	const FName MapPackage = GetMapPackage(World);
	if (!Day || Day->GetDay() == MAX_int32 || !Keys || !Loot || !Quest || !Needs || !Health || !MaxHealth ||
		!FPackageName::IsValidLongPackageName(MapPackage.ToString()) || !FPackageName::DoesPackageExist(MapPackage.ToString()))
	{
		return false;
	}

	UKapsCheckpointSave* Saved = NewObject<UKapsCheckpointSave>(this);
	Saved->Health = ReadStat(*Attributes, *Health);
	Saved->MaxHealth = ReadStat(*Attributes, *MaxHealth);
	if (!(Saved->Health > 0.0f && Saved->Health <= Saved->MaxHealth && FMath::IsFinite(Saved->MaxHealth)))
	{
		return false;
	}

	int32 LatestSlot;
	const UKapsCheckpointSave* Latest = FindLastCheckpoint(LatestSlot);
	if (Latest && Latest->Revision == MAX_int64)
	{
		return false;
	}
	Saved->Version = SaveVersion;
	Saved->Revision = Latest ? Latest->Revision + 1 : 1;
	Saved->MapPackage = MapPackage;
	Saved->RespawnTransform = RespawnTransform;
	Saved->RespawnTransform.SetScale3D(FVector::OneVector);
	if (const FNumericProperty* Slot = FindFProperty<FNumericProperty>(Player->GetClass(), TEXT("ActiveWeaponSlot")))
	{
		Saved->WeaponSlot = FMath::RoundToInt(ReadStat(*Player, *Slot));
	}
	Saved->Dungeon = Day->MakeNextDayState();
	Saved->Keys = Keys->GetKeyState();
	Saved->Loot = Loot->GetLootState();
	Saved->SideQuest = Quest->GetStage();
    Saved->Jobs = Quest->GetJobs();
    Saved->JobSeed = Quest->GetJobSeed();
	Saved->Needs = Needs->GetNeedsState();
	Saved->Needs.Fatigue = 0.0f;

	// Rotate between two slots so an interrupted write leaves the previous checkpoint readable.
	if (!UGameplayStatics::SaveGameToSlot(Saved, GetSlotName(LatestSlot == 0 ? 1 : 0), 0))
	{
		return false;
	}
	Needs->RestoreNeedsState(Saved->Needs);
	Day->RestoreDungeonDayState(Saved->Dungeon);
	return true;
}

bool UKapsCheckpointSubsystem::TryLoadCheckpoint()
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (bCheckpointBusy || !World || (PendingPlayerState && RestoreSourceWorld.Get() != World))
	{
		return false;
	}

	int32 SlotIndex;
	UKapsCheckpointSave* Saved = FindLastCheckpoint(SlotIndex);
	if (!Saved)
	{
		return false;
	}

	TGuardValue<bool> Busy(bCheckpointBusy, true);
	bArriveAtPlayerStart = false;
	PendingPlayerState = Saved;
	RestoreSourceWorld = World;
	ApplyRunState(*Saved);
	UGameplayStatics::SetGamePaused(World, false);
	UGameplayStatics::OpenLevel(World, Saved->MapPackage);
	return true;
}

void UKapsCheckpointSubsystem::ApplyRunState(const UKapsCheckpointSave& Saved) const
{
	UGameInstance* Game = GetGameInstance();
	Game->GetSubsystem<UKapsDungeonKeySubsystem>()->RestoreKeyState(Saved.Keys);
	Game->GetSubsystem<UKapsLootSubsystem>()->RestoreLootState(Saved.Loot);
	Game->GetSubsystem<UKapsSideQuestSubsystem>()->RestoreStage(Saved.SideQuest);
    Game->GetSubsystem<UKapsSideQuestSubsystem>()->RestoreJobs(Saved.Jobs,Saved.JobSeed);
	Game->GetSubsystem<UKapsNeedsSubsystem>()->RestoreNeedsState(Saved.Needs);
	Game->GetSubsystem<UKapsDungeonDaySubsystem>()->RestoreDungeonDayState(Saved.Dungeon);
}

bool UKapsCheckpointSubsystem::Travel(ACharacter* Player, FName Destination, FName ArrivalTag)
{
    if (!IsValid(Player) || PendingPlayerState || !FPackageName::DoesPackageExist(Destination.ToString())) return false;
    const auto* Attr = GetPlayerAttributes(*Player);
    const auto* HP = Attr ? GetHealthProperty(*Attr) : nullptr;
    const auto* Max = Attr ? FindFProperty<FNumericProperty>(Attr->GetClass(), TEXT("MaxHealth")) : nullptr;
    if (!HP || !Max || ReadStat(*Attr,*HP) <= 0) return false;
    PendingPlayerState = NewObject<UKapsCheckpointSave>(this);
    PendingPlayerState->MapPackage = Destination;
    PendingPlayerState->Health = ReadStat(*Attr,*HP);
    PendingPlayerState->MaxHealth = ReadStat(*Attr,*Max);
    if (const auto* Slot = FindFProperty<FNumericProperty>(Player->GetClass(),TEXT("ActiveWeaponSlot")))
        PendingPlayerState->WeaponSlot = FMath::RoundToInt(ReadStat(*Player,*Slot));
    bArriveAtPlayerStart = true;
    PendingArrivalTag = ArrivalTag;
    RestoreSourceWorld = Player->GetWorld();
    UGameplayStatics::OpenLevel(Player, Destination);
    return true;
}

void UKapsCheckpointSubsystem::ApplyPendingPlayerState(ACharacter* Player)
{
	if (!PendingPlayerState || !IsValid(Player) || !Player->HasActorBegunPlay() ||
		Player->GetWorld() == RestoreSourceWorld.Get() ||
		GetMapPackage(Player->GetWorld()) != PendingPlayerState->MapPackage)
	{
		return;
	}

	if (UActorComponent* Attributes = GetPlayerAttributes(*Player))
	{
		if (const FNumericProperty* Health = GetHealthProperty(*Attributes))
		{
			if (const FNumericProperty* MaxHealth = FindFProperty<FNumericProperty>(Attributes->GetClass(), TEXT("MaxHealth")))
			{
				WriteStat(*Attributes, *MaxHealth, PendingPlayerState->MaxHealth);
			}
			WriteStat(*Attributes, *Health, PendingPlayerState->Health);
		}
	}
	if (!bArriveAtPlayerStart) Player->SetActorLocationAndRotation(PendingPlayerState->RespawnTransform.GetLocation(),
		PendingPlayerState->RespawnTransform.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	else if (!PendingArrivalTag.IsNone())
	{
		for (TActorIterator<ATargetPoint> It(Player->GetWorld()); It; ++It)
		{
			if (!It->ActorHasTag(PendingArrivalTag)) continue;
			Player->SetActorLocationAndRotation(It->GetActorLocation(), It->GetActorRotation(), false, nullptr, ETeleportType::TeleportPhysics);
			break;
		}
	}
	bArriveAtPlayerStart = false;
	PendingArrivalTag = NAME_None;
	RestoreWeaponSlot(*Player, PendingPlayerState->WeaponSlot == 2 ? 1 : PendingPlayerState->WeaponSlot);
	PendingPlayerState = nullptr;
	RestoreSourceWorld.Reset();
}

void UKapsCheckpointSubsystem::StartNewRun()
{
	PendingPlayerState = nullptr;
	RestoreSourceWorld.Reset();
	UGameInstance* Game = GetGameInstance();
	Game->GetSubsystem<UKapsDungeonKeySubsystem>()->ResetKeys();
	Game->GetSubsystem<UKapsLootSubsystem>()->ResetLoot();
	Game->GetSubsystem<UKapsSideQuestSubsystem>()->ResetForNewRun();
	Game->GetSubsystem<UKapsNeedsSubsystem>()->ResetNeeds();
	Game->GetSubsystem<UKapsDungeonDaySubsystem>()->ResetDungeonDay();
}
