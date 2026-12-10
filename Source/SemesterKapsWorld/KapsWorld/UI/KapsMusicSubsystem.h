#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/Actor.h"
#include "KapsMusicSubsystem.generated.h"

class UAudioComponent;
class USoundBase;

UCLASS()
class SEMESTERKAPSWORLD_API UKapsMusicSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    UFUNCTION(BlueprintCallable, Category="KapsWorld|Music") void PlayMusic(USoundBase* Track, bool bPersistAcrossLevels = false);
    UFUNCTION(BlueprintCallable, Category="KapsWorld|Music") void StopMusic();
    UFUNCTION(BlueprintCallable, Category="KapsWorld|Music") void SetMusicVolume(float Volume);
    UFUNCTION(BlueprintPure, Category="KapsWorld|Music") float GetMusicVolume() const { return MusicVolume; }
private:
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> MusicComponent;
    float MusicVolume = 1.f;
};

UCLASS(Blueprintable, meta=(DisplayName="Kaps Music Player"))
class SEMESTERKAPSWORLD_API AKapsMusicPlayer : public AActor
{
    GENERATED_BODY()
public:
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Music") TObjectPtr<USoundBase> Track;
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Music") bool bPersistAcrossLevels = false;
protected:
    virtual void BeginPlay() override;
};
