// KapsEnemyBase.h
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "KapsWorld/AI/KapsResourceTypes.h"
#include "KapsWorld/AI/KapsEnemyRow.h"
#include "KapsEnemyBase.generated.h"

class AController;
class UProgressBar;
class UTextRenderComponent;
class UWidgetComponent;
struct FDamageEvent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnEnemyHealthChanged,
	float,
	NewHealth,
	float,
	HealthDelta
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnEnemyDied,
	AActor*,
	Enemy
);

UCLASS()
class SEMESTERKAPSWORLD_API AKapsEnemyBase : public ACharacter
{
	GENERATED_BODY()

public:
	AKapsEnemyBase();
	virtual void Tick(float DeltaSeconds) override;

	virtual float TakeDamage(
		float DamageAmount,
		FDamageEvent const& DamageEvent,
		AController* EventInstigator,
		AActor* DamageCauser
	) override;

	UFUNCTION(BlueprintPure, Category = "Enemy|Health")
	bool IsDead() const;
    void ScaleSpawnHealth(float Multiplier);
    void OverrideSpawnHealth(float Value);
    void OverrideSpawnDamage(float Value) { SpawnDamageOverride = FMath::Max(0.f, Value); }
    void OverrideSpawnLoot(int32 MinSilver, int32 MaxSilver, FName WeaponId, float WeaponChance);
    virtual void ApplyProfile(const FKapsEnemyRow& Row);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Enemy|Animation") TObjectPtr<UAnimMontage> StrikeMontage;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy|Movement", meta=(ClampMin="100", Units="cm"))
    float PatrolRadius = 720.f;

	UFUNCTION(BlueprintPure, Category = "Enemy|Health")
	float GetHealthPercent() const;

	UPROPERTY(BlueprintAssignable, Category = "Enemy|Health")
	FOnEnemyHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Enemy|Health")
	FOnEnemyDied OnEnemyDied;

protected:
	virtual void BeginPlay() override;

    void PlayProfileStrike();
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> IdleClip;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> WalkClip;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> StrikeClip;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StaticBody;
    float StrikeEndsAt=0;
    bool bWalkingPose=false;
	void Die();
    float ResolveAttackDamage(float BaseDamage) const { return SpawnDamageOverride.Get(BaseDamage); }
	void SpawnResourceDrops();
	void SpawnResourceDrop(const FKapsResourceDrop& Drop);
	void UpdateHealthDisplay();
	void FaceHealthDisplayToCamera();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Health")
	TObjectPtr<UTextRenderComponent> HealthText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Health")
	TObjectPtr<UWidgetComponent> HealthBar;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Death",
		meta = (ClampMin = "0.1", Units = "s"))
	float DeathSinkDuration = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Death",
		meta = (ClampMin = "0.0", Units = "cm"))
	float DeathSinkDepth = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Health",
		meta = (ClampMin = "1.0"))
	float MaxHealth = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Loot")
	TArray<FKapsResourceDrop> ResourceDrops;

	/** Default payout when ResourceDrops does not have a Silver entry. Set to zero to disable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Loot", meta = (ClampMin = "0"))
	int32 DefaultSilverDrop = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Loot",
		meta = (ClampMin = "0.0", Units = "cm"))
	float LootScatterRadius = 80.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Health")
	float CurrentHealth = 50.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Health")
	bool bIsDead = false;

private:
	UPROPERTY(Transient) TObjectPtr<UProgressBar> HealthBarWidget;
	FVector DeathStartLocation = FVector::ZeroVector;
	float DeathElapsed = 0.0f;
    TOptional<float> SpawnDamageOverride;
    FName QuestTarget;
};
