#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/DataTable.h"
#include "KapsLootSubsystem.generated.h"

class ACharacter;

USTRUCT(BlueprintType)
struct SEMESTERKAPSWORLD_API FKapsSwordRow : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) float BonusDamage = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0")) int32 Price = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UMaterialInterface> Material;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UTexture2D> Icon;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bBow = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 SellPrice = 0;
};

USTRUCT(BlueprintType)
struct FKapsLootState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Loot")
	int32 Silver = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Loot")
	TArray<FName> WeaponIds;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Loot")
    int32 AttackTraining = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) int32 EnduranceTraining = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) int32 Potions = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) TMap<FName,int32> Resources;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) FName RightHand = TEXT("StarterSword");
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) FName EquippedBow = TEXT("Bow");
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) FName LeftHand;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame) bool bUseLeftHand = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Loot")
	TSet<FName> OpenedChestIds;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FKapsLootChanged);

/** Loot for the current run. Callers handle disk persistence and resolve weapon IDs. */
UCLASS()
class SEMESTERKAPSWORLD_API UKapsLootSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "KapsWorld|Loot")
	int32 GetSilver() const { return State.Silver; }

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Loot")
	bool GrantSilver(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Loot")
	bool TrySpendSilver(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Loot")
	TArray<FName> GetWeaponIds() const { return State.WeaponIds; }

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Loot")
	bool AddWeapon(FName WeaponId);

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Loot")
	bool RemoveWeapon(FName WeaponId);

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Loot")
	bool IsChestOpened(FName ChestId) const { return State.OpenedChestIds.Contains(ChestId); }

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Loot")
	bool TryClaimChest(FName ChestId, int32 SilverReward, FName WeaponReward);

	UFUNCTION(BlueprintPure, Category = "KapsWorld|Loot")
	FKapsLootState GetLootState() const { return State; }

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Loot")
	void RestoreLootState(const FKapsLootState& SavedState);

	UFUNCTION(BlueprintCallable, Category = "KapsWorld|Loot")
	void ResetLoot();

    UFUNCTION(BlueprintPure, Category="Equipment")
    bool OwnsBow() const;

    UFUNCTION(BlueprintCallable, Category="Equipment")
    bool TradeBow(bool bBuying, int32 Price);

    UFUNCTION(BlueprintCallable, Category="Equipment")
    bool BuyAttackTraining(int32 Price);
    UFUNCTION(BlueprintCallable, Category="Equipment") bool BuyEndurance(int32 Price);
    float GetAttackCostMultiplier() const { return 1.f - .05f * State.EnduranceTraining; }

	UPROPERTY(BlueprintAssignable, Category = "KapsWorld|Loot")
	FKapsLootChanged OnLootChanged;

private:
	UPROPERTY(Transient) TObjectPtr<UDataTable> SwordTable;
    FKapsLootState State;
public:
    UFUNCTION(BlueprintPure, Category="Equipment")
    TArray<FName> GetCatalogIds(bool OwnedOnly) const;
    UFUNCTION(BlueprintPure, Category="Equipment")
    bool IsBow(FName Id) const;
    UFUNCTION(BlueprintPure, Category="Equipment")
    int32 GetSellPrice(FName Id) const;
    UFUNCTION(BlueprintPure, Category="Equipment") float GetWeaponDamage(FName Id) const;
    UFUNCTION(BlueprintCallable, Category="Equipment")
    bool EquipItem(FName Id);
    UFUNCTION(BlueprintPure, Category="Equipment")
    FName EquippedBow() const;
    const FKapsSwordRow* FindSword(FName Id) const;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    UFUNCTION(BlueprintPure, Category="Equipment") TArray<FName> GetOwnedSwords() const;
    UFUNCTION(BlueprintPure, Category="Equipment") FName GetActiveSword() const { return State.bUseLeftHand ? State.LeftHand : State.RightHand; }
    UFUNCTION(BlueprintPure, Category="Equipment") FText GetSwordName(FName Id) const;
    UFUNCTION(BlueprintPure, Category="Equipment") int32 GetSwordPrice(FName Id) const;
    UFUNCTION(BlueprintPure, Category="Equipment") float GetDamageBonus(bool bMelee) const;
    UFUNCTION(BlueprintPure, Category="Equipment") UMaterialInterface* GetSwordMaterial() const;
    UFUNCTION(BlueprintCallable, Category="Equipment") bool AssignSword(FName SwordId, bool bLeftHand);
    UFUNCTION(BlueprintCallable, Category="Equipment") bool BuySword(FName SwordId);
    UFUNCTION(BlueprintCallable, Category="Equipment") bool SellSword(FName SwordId);
    UFUNCTION(BlueprintPure, Category="Equipment") int32 GetPotionCount() const { return State.Potions; }
    UFUNCTION(BlueprintCallable, Category="Loot") bool GrantResource(FName Id,int32 Amount);
    UFUNCTION(BlueprintCallable, Category="Equipment") bool BuyPotion(int32 Price);
    static bool HealLivingPlayer(ACharacter* Player, float Healing);
    UFUNCTION(BlueprintCallable, Category="Equipment") bool DrinkPotion(ACharacter* Player, float Healing = 35);
};
