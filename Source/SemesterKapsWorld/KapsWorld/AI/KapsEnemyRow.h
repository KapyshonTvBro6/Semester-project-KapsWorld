#pragma once
#include "Engine/DataTable.h"
#include "KapsEnemyRow.generated.h"

class AKapsEnemyBase;
class USkeletalMesh;
class UAnimInstance;
class UAnimMontage;

USTRUCT(BlueprintType)
struct FKapsEnemyRow : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere,BlueprintReadWrite) TSubclassOf<AKapsEnemyBase> EnemyClass;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) TSoftObjectPtr<USkeletalMesh> Body;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) TArray<TSoftObjectPtr<USkeletalMesh>> BodyParts;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> StaticBody;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) FName QuestTarget;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) FTransform MeshTransform;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) TSoftObjectPtr<UAnimSequence> Idle;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) TSoftObjectPtr<UAnimSequence> Walk;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) TSoftObjectPtr<UAnimSequence> Strike;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) TSubclassOf<UAnimInstance> AnimationBlueprint;
    UPROPERTY(EditAnywhere,BlueprintReadWrite) TObjectPtr<UAnimMontage> AttackMontage;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,meta=(ClampMin="1")) float Health=50;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,meta=(ClampMin="0")) float Damage=10;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,meta=(ClampMin="1")) float MoveSpeed=260;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,meta=(ClampMin="1")) float Reach=150;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,meta=(ClampMin=".1")) float Cooldown=1;
};

