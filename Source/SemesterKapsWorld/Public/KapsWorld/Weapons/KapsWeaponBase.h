#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "KapsWeaponBase.generated.h"

class APawn;
class UMaterialInterface;
class UStaticMeshComponent;

UCLASS(Abstract, Blueprintable)
class SEMESTERKAPSWORLD_API AKapsWeaponBase : public AActor
{
	GENERATED_BODY()

public:
	AKapsWeaponBase();
	float GetBaseDamage() const { return Damage; }
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Weapon|Attack")
	bool TryPrimaryAttack();

	UFUNCTION(BlueprintPure, Category = "Weapon|Attack")
	bool IsPrimaryAttackReady() const;

protected:
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Weapon|Attack")
	bool CanPerformPrimaryAttack() const;

	virtual bool CanPerformPrimaryAttack_Implementation() const;

	UFUNCTION(BlueprintImplementableEvent, Category = "Weapon|Attack")
	void PerformPrimaryAttack();

	UPROPERTY(
		EditDefaultsOnly,
		BlueprintReadOnly,
		Category = "Weapon|Stats",
		meta = (ClampMin = "0.0")
	)
	float Damage = 25.0f;

	UPROPERTY(
		EditDefaultsOnly,
		BlueprintReadOnly,
		Category = "Weapon|Attack",
		meta = (ClampMin = "0.0", Units = "s")
	)
	float AttackCooldown = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Animation")
	TObjectPtr<class UAnimMontage> AttackMontage;

	// -1 keeps the migrated defaults of the existing sword, pistol and automatic.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Attack", meta = (ClampMin = "-1", ClampMax = "100"))
	float AttackSatietyCost = -1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Melee")
	bool bUseMeleeSwing = false;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Melee", meta = (ClampMin = "0.01", Units = "s"))
	float WindupSeconds = 0.20f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Melee", meta = (ClampMin = "0.01", Units = "s"))
	float ContactSeconds = 0.16f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Melee", meta = (ClampMin = "0.01", Units = "s"))
	float RecoverySeconds = 0.11f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Melee", meta = (ClampMin = "50", Units = "cm"))
	float SwingReach = 170.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Melee", meta = (ClampMin = "1", Units = "cm"))
	float SwingThickness = 15.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Melee", meta = (ClampMin = "5", ClampMax = "85"))
	float SwingHalfAngle = 65.0f;

private:
	UFUNCTION() void UpdateEquipmentAppearance();
    UPROPERTY(Transient) TObjectPtr<USceneComponent> AxePivot;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Equipment", meta=(AllowPrivateAccess="true"))
    FRotator AxeGripRotation = FRotator(-90.f, 0.f, 0.f);
    UPROPERTY(Transient) TObjectPtr<USceneComponent> BladePivot;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> BackBow;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> OriginalBladeMaterial;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BladeSurface;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> BowLimbs;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> BowGrip;
    FVector BowRestPosition = FVector::ZeroVector;
    FTimerHandle BowRecoilTimer;
    void ResetBowPose();
    bool bBladeInLeftHand = false;
    bool bGripAttached = false;
    FVector2D GetContactWindow() const;
    APawn* FindWielder() const;
	bool UsesMeleeSwing() const;
	float GetSatietyCost() const;
	float GetAttackDelay() const;
	void StartSwing(APawn* Wielder);
	void TraceSwing(APawn& Wielder, float PreviousAngle, float CurrentAngle);
	void EndSwing();

	double LastAttackTime = -1.0e9;
	TWeakObjectPtr<APawn> SwingWielder;
	TSet<TWeakObjectPtr<AActor>> SwingHits;
	FQuat RestRotation = FQuat::Identity;
	FVector SwingForward = FVector::ForwardVector;
	float SwingElapsed = 0.0f;
};

UCLASS()
class SEMESTERKAPSWORLD_API UKapsAttackCooldown : public UWorldSubsystem
{
	GENERATED_BODY()

	friend class AKapsWeaponBase;
	double ReadyAt = 0.0;
	bool bAcceptingAttack = false;
};
