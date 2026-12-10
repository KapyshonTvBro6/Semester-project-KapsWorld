#pragma once

#include "CoreMinimal.h"
#include "KapsWorld/AI/KapsEnemyBase.h"
#include "KapsRangedEnemy.generated.h"

class AKapsEnemyProjectile;

UCLASS()
class SEMESTERKAPSWORLD_API AKapsRangedEnemy : public AKapsEnemyBase
{
	GENERATED_BODY()

public:
	AKapsRangedEnemy();
    virtual void ApplyProfile(const FKapsEnemyRow& Row) override;
	
	virtual void BeginPlay() override;
    virtual void PostInitializeComponents() override;
    virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Enemy|Attack")
	bool TryRangedAttack(AActor* Target);

	UFUNCTION(BlueprintPure, Category = "Enemy|Attack")
	bool CanAttack() const;

	UFUNCTION(BlueprintPure, Category = "Enemy|Attack")
	float GetAttackRange() const
	{
		return AttackRange;
	}

protected:
    void ResetAttackCooldown();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Presentation")
    FName BowHand = TEXT("hand_l");
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Presentation")
    FTransform BowOffset;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Presentation")
    bool bKeepBowUpright = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Presentation")
    FRotator UprightBowRotation = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Presentation")
    TObjectPtr<UStaticMesh> BowMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AI|Presentation")
    TObjectPtr<USceneComponent> BowGrip;
    void AttachBow();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Combat")
	TSubclassOf<AKapsEnemyProjectile> ProjectileClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Combat",
		meta = (ClampMin = "1.0", Units = "cm/s"))
	float ProjectileSpeed = 1200.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Movement",
		meta = (ClampMin = "1.0", Units = "cm/s"))
	float MovementSpeed = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Combat",
		meta = (ClampMin = "1.0"))
	float AttackDamage = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Combat",
		meta = (ClampMin = "1.0", Units = "cm"))
	float AttackRange = 800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Combat",
		meta = (ClampMin = "0.1", Units = "s"))
	float FireCooldown = 1.5f;

private:
	bool bAttackOnCooldown = false;
	FTimerHandle AttackCooldownTimer;
};
