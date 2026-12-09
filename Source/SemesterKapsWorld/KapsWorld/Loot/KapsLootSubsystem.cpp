#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "GameFramework/Character.h"
#include "KapsWorld/Weapons/KapsWeaponBase.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UnrealType.h"

bool UKapsLootSubsystem::GrantSilver(int32 Amount)
{
	if (Amount <= 0 || Amount > MAX_int32 - State.Silver)
	{
		return false;
	}

	State.Silver += Amount;
	OnLootChanged.Broadcast();
	return true;
}

bool UKapsLootSubsystem::TrySpendSilver(int32 Amount)
{
	if (Amount <= 0 || Amount > State.Silver)
	{
		return false;
	}

	State.Silver -= Amount;
	OnLootChanged.Broadcast();
	return true;
}

bool UKapsLootSubsystem::AddWeapon(FName WeaponId)
{
	if (WeaponId.IsNone() || State.WeaponIds.Contains(WeaponId))
	{
		return false;
	}

	if (IsBow(WeaponId) && !OwnsBow()) State.EquippedBow = WeaponId;
	State.WeaponIds.Add(WeaponId);
	OnLootChanged.Broadcast();
	return true;
}

bool UKapsLootSubsystem::RemoveWeapon(FName WeaponId)
{
	if (State.WeaponIds.RemoveSingle(WeaponId) == 0)
	{
		return false;
	}

	if (State.EquippedBow == WeaponId) State.EquippedBow = EquippedBow();
	if (State.LeftHand == WeaponId) State.LeftHand = TEXT("StarterSword");
	if (State.RightHand == WeaponId) State.RightHand = TEXT("StarterSword");
	OnLootChanged.Broadcast();
	return true;
}

bool UKapsLootSubsystem::TryClaimChest(FName ChestId, int32 SilverReward, FName WeaponReward)
{
	if (ChestId.IsNone() || IsChestOpened(ChestId) || SilverReward < 0 ||
		SilverReward > MAX_int32 - State.Silver || (SilverReward == 0 && WeaponReward.IsNone()))
	{
		return false;
	}

	State.OpenedChestIds.Add(ChestId);
	State.Silver += SilverReward;
	if (!WeaponReward.IsNone())
	{
		if (IsBow(WeaponReward) && !OwnsBow()) State.EquippedBow = WeaponReward;
		State.WeaponIds.AddUnique(WeaponReward);
	}

	OnLootChanged.Broadcast();
	return true;
}

void UKapsLootSubsystem::RestoreLootState(const FKapsLootState& SavedState)
{
	State.Resources.Reset();
    for (const auto& Item : SavedState.Resources)
        if (!Item.Key.IsNone() && Item.Value > 0) State.Resources.Add(Item.Key,Item.Value);
    State.EnduranceTraining = FMath::Clamp(SavedState.EnduranceTraining, 0, 10);
    State.Potions = FMath::Max(0, SavedState.Potions);
    State.RightHand = SavedState.RightHand;
    State.EquippedBow = SavedState.EquippedBow;
    State.LeftHand = SavedState.LeftHand;
    State.bUseLeftHand = SavedState.bUseLeftHand;
    State.AttackTraining = FMath::Clamp(SavedState.AttackTraining, 0, 100);
	State.Silver = FMath::Max(0, SavedState.Silver);
	State.OpenedChestIds = SavedState.OpenedChestIds;
	State.OpenedChestIds.Remove(NAME_None);
	State.WeaponIds.Reset(SavedState.WeaponIds.Num());
	for (const FName WeaponId : SavedState.WeaponIds)
	{
		if (!WeaponId.IsNone())
		{
			State.WeaponIds.AddUnique(WeaponId == TEXT("Axe") || WeaponId == TEXT("Pistol") || WeaponId == TEXT("AutoGun") ? FName(TEXT("Bow")) : WeaponId);
		}
	}

    if (!GetOwnedSwords().Contains(GetActiveSword()))
    {
        State.RightHand = TEXT("StarterSword");
        State.bUseLeftHand = false;
    }
    if (!State.WeaponIds.Contains(State.EquippedBow))
        for (FName Id : State.WeaponIds)
            if (IsBow(Id)) { State.EquippedBow = Id; break; }
	OnLootChanged.Broadcast();
}

void UKapsLootSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    SwordTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/KapsWorld/Loot/DT_Swords.DT_Swords"));
}

TArray<FName> UKapsLootSubsystem::GetCatalogIds(bool OwnedOnly) const
{
    TArray<FName> Ids = SwordTable ? SwordTable->GetRowNames() : TArray<FName>();
    if (OwnedOnly)
        Ids.RemoveAll([this](FName Id){ return Id != TEXT("StarterSword") && !State.WeaponIds.Contains(Id); });
    if (!OwnedOnly) Ids.Remove(TEXT("WoodAxe"));
    Ids.Sort([this](FName A, FName B)
    {
        if (IsBow(A) != IsBow(B)) return !IsBow(A);
        return GetSwordPrice(A) < GetSwordPrice(B);
    });
    return Ids;
}

bool UKapsLootSubsystem::IsBow(FName Id) const
{
    const FKapsSwordRow* Row = FindSword(Id);
    return Id == TEXT("Bow") || (Row && Row->bBow);
}

FName UKapsLootSubsystem::EquippedBow() const
{
    if (State.WeaponIds.Contains(State.EquippedBow) && IsBow(State.EquippedBow)) return State.EquippedBow;
    for (FName Id : State.WeaponIds) if (IsBow(Id)) return Id;
    return NAME_None;
}

bool UKapsLootSubsystem::OwnsBow() const
{
    return State.WeaponIds.ContainsByPredicate([this](FName Id){ return IsBow(Id); });
}

float UKapsLootSubsystem::GetWeaponDamage(FName Id) const
{
    const TCHAR* Path = IsBow(Id) ? TEXT("/Game/Weapons/Ranged/BP_Bow.BP_Bow_C") : TEXT("/Game/Weapons/Melee/BP_Sword.BP_Sword_C");
    const UClass* Base = LoadClass<AKapsWeaponBase>(nullptr,Path);
    const auto* Row = FindSword(Id);
    return (Base ? Base->GetDefaultObject<AKapsWeaponBase>()->GetBaseDamage() : 0.f) + (Row ? Row->BonusDamage : 0.f) + State.AttackTraining * 5.f;
}

int32 UKapsLootSubsystem::GetSellPrice(FName Id) const
{
    const FKapsSwordRow* Row = FindSword(Id);
    if (!Row || Row->Price < 2) return 0;
    return FMath::Clamp(Row->SellPrice > 0 ? Row->SellPrice : Row->Price / 2, 1, Row->Price - 1);
}

bool UKapsLootSubsystem::EquipItem(FName Id)
{
    if (!IsBow(Id)) return AssignSword(Id, false);
    if (!State.WeaponIds.Contains(Id)) return false;
    State.EquippedBow = Id;
    OnLootChanged.Broadcast();
    return true;
}

const FKapsSwordRow* UKapsLootSubsystem::FindSword(FName Id) const
{
    return SwordTable && !Id.IsNone() ? SwordTable->FindRow<FKapsSwordRow>(Id, TEXT("Equipment"), false) : nullptr;
}

TArray<FName> UKapsLootSubsystem::GetOwnedSwords() const
{
    TArray<FName> Result{TEXT("StarterSword")};
    for (FName Id : State.WeaponIds)
        if (FindSword(Id) && !IsBow(Id)) Result.AddUnique(Id);
    return Result;
}

FText UKapsLootSubsystem::GetSwordName(FName Id) const
{
    if (const auto* Row = FindSword(Id)) return Row->DisplayName;
    return FText::FromString(Id.IsNone() ? TEXT("пусто") : Id == TEXT("Bow") ? TEXT("Лук") : TEXT("Старый меч"));
}

int32 UKapsLootSubsystem::GetSwordPrice(FName Id) const
{
    const auto* Row = FindSword(Id);
    return Row ? Row->Price : INDEX_NONE;
}

float UKapsLootSubsystem::GetDamageBonus(bool bMelee) const
{
    const auto* Row = FindSword(bMelee ? GetActiveSword() : EquippedBow());
    return State.AttackTraining * 5.f + (Row ? Row->BonusDamage : 0.f);
}

UMaterialInterface* UKapsLootSubsystem::GetSwordMaterial() const
{
    const auto* Row = FindSword(GetActiveSword());
    return Row ? Row->Material.LoadSynchronous() : nullptr;
}

bool UKapsLootSubsystem::AssignSword(FName SwordId, bool bLeftHand)
{
    if (!GetOwnedSwords().Contains(SwordId)) return false;
    FName& Selected = bLeftHand ? State.LeftHand : State.RightHand;
    FName& Other = bLeftHand ? State.RightHand : State.LeftHand;
    if (Other == SwordId) Swap(Selected, Other);
    else Selected = SwordId;
    State.bUseLeftHand = bLeftHand;
    OnLootChanged.Broadcast();
    return true;
}

bool UKapsLootSubsystem::BuySword(FName SwordId)
{
    const int32 Price = GetSwordPrice(SwordId);
    if (Price <= 0 || State.Silver < Price || SwordId == TEXT("StarterSword") || State.WeaponIds.Contains(SwordId)) return false;
    State.Silver -= Price;
    if (IsBow(SwordId) && !OwnsBow()) State.EquippedBow = SwordId;
    State.WeaponIds.Add(SwordId);
    OnLootChanged.Broadcast();
    return true;
}

bool UKapsLootSubsystem::SellSword(FName Id)
{
    const int32 Price = GetSellPrice(Id);
    if (Id == TEXT("StarterSword") || Price <= 0 || !State.WeaponIds.Contains(Id) || State.Silver > MAX_int32-Price) return false;
    State.WeaponIds.Remove(Id);
    if (Id == State.EquippedBow)
    {
        State.EquippedBow = NAME_None;
        for (const FName Other : State.WeaponIds)
            if (IsBow(Other)) { State.EquippedBow = Other; break; }
    }
    State.Silver += Price;
    if (State.LeftHand == Id) State.LeftHand = NAME_None;
    if (State.RightHand == Id) State.RightHand = NAME_None;
    if (GetActiveSword().IsNone())
    {
        if (State.RightHand.IsNone() && State.LeftHand.IsNone()) State.RightHand = TEXT("StarterSword");
        State.bUseLeftHand = State.RightHand.IsNone();
    }
    OnLootChanged.Broadcast();
    return true;
}

bool UKapsLootSubsystem::GrantResource(FName Id, int32 Amount)
{
    if (Id.IsNone() || Amount <= 0 || State.Resources.FindRef(Id) > MAX_int32-Amount) return false;
    State.Resources.FindOrAdd(Id) += Amount;
    OnLootChanged.Broadcast();
    return true;
}

bool UKapsLootSubsystem::BuyPotion(int32 Price)
{
    if (Price <= 0 || State.Silver < Price || State.Potions == MAX_int32) return false;
    State.Silver -= Price;
    ++State.Potions;
    OnLootChanged.Broadcast();
    return true;
}

bool UKapsLootSubsystem::DrinkPotion(ACharacter* Player, float Healing)
{
    if (State.Potions <= 0 || !Player || Player->GetGameInstance() != GetGameInstance() || !HealLivingPlayer(Player, Healing)) return false;
    --State.Potions;
    OnLootChanged.Broadcast();
    return true;
}

bool UKapsLootSubsystem::HealLivingPlayer(ACharacter* Player, float Healing)
{
    if (!IsValid(Player) || !Player->IsPlayerControlled() || !FMath::IsFinite(Healing) || Healing <= 0.f) return false;
    TInlineComponentArray<UActorComponent*> Components(Player);
    for (UActorComponent* C : Components)
    {
        if (!C->GetClass()->GetName().Contains(TEXT("BPC_Attributes"))) continue;
        auto* HP = FindFProperty<FNumericProperty>(C->GetClass(), TEXT("CurrentsHealth"));
        if (!HP) HP = FindFProperty<FNumericProperty>(C->GetClass(), TEXT("CurrentHealth"));
        auto* Max = FindFProperty<FNumericProperty>(C->GetClass(), TEXT("MaxHealth"));
        if (!HP || !Max || !HP->IsFloatingPoint() || !Max->IsFloatingPoint()) return false;
        void* Value = HP->ContainerPtrToValuePtr<void>(C);
        const double Current = HP->GetFloatingPointPropertyValue(Value);
        const double Maximum = Max->GetFloatingPointPropertyValue(Max->ContainerPtrToValuePtr<void>(C));
        if (Current <= 0 || Current >= Maximum) return false;
        HP->SetFloatingPointPropertyValue(Value, FMath::Min(Maximum, Current + Healing));

        return true;
    }
    return false;
}

void UKapsLootSubsystem::ResetLoot()
{
	RestoreLootState(FKapsLootState());
}

bool UKapsLootSubsystem::TradeBow(bool bBuying, int32 Price)
{
    if (Price <= 0 || bBuying == OwnsBow()) return false;
    if (bBuying)
    {
        if (State.Silver < Price) return false;
        State.Silver -= Price;
        State.WeaponIds.Add(TEXT("Bow"));
    }
    else
    {
        if (State.Silver > MAX_int32 - Price) return false;
        State.Silver += Price;
        State.WeaponIds.Remove(TEXT("Bow"));
    }
    OnLootChanged.Broadcast();
    return true;
}

bool UKapsLootSubsystem::BuyAttackTraining(int32 Price)
{
    if (Price <= 0 || State.Silver < Price || State.AttackTraining >= 100) return false;
    State.Silver -= Price;
    ++State.AttackTraining;
    OnLootChanged.Broadcast();
    return true;
}

bool UKapsLootSubsystem::BuyEndurance(int32 Price)
{
    if (Price <= 0 || State.Silver < Price || State.EnduranceTraining >= 10) return false;
    State.Silver -= Price;
    ++State.EnduranceTraining;
    OnLootChanged.Broadcast();
    return true;
}
