#include "KapsWorld/UI/KapsMusicSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundBase.h"

void UKapsMusicSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    GConfig->GetFloat(TEXT("KapsWorld.Audio"), TEXT("MusicVolume"), MusicVolume, GGameUserSettingsIni);
    MusicVolume = FMath::Clamp(MusicVolume, 0.f, 1.f);
}

void UKapsMusicSubsystem::Deinitialize()
{
    StopMusic();
    Super::Deinitialize();
}

void UKapsMusicSubsystem::PlayMusic(USoundBase* Track, bool bPersistAcrossLevels)
{
    if (!Track) return;
    if (IsValid(MusicComponent) && MusicComponent->Sound == Track && MusicComponent->IsPlaying()) return;
    StopMusic();
    MusicComponent = UGameplayStatics::SpawnSound2D(this, Track, MusicVolume, 1.f, 0.f, nullptr, bPersistAcrossLevels, true);
}

void UKapsMusicSubsystem::StopMusic()
{
    if (IsValid(MusicComponent)) MusicComponent->Stop();
    MusicComponent = nullptr;
}

void UKapsMusicSubsystem::SetMusicVolume(float Volume)
{
    MusicVolume = FMath::Clamp(Volume, 0.f, 1.f);
    if (IsValid(MusicComponent)) MusicComponent->SetVolumeMultiplier(MusicVolume);
    GConfig->SetFloat(TEXT("KapsWorld.Audio"), TEXT("MusicVolume"), MusicVolume, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

void AKapsMusicPlayer::BeginPlay()
{
    Super::BeginPlay();
    if (Track && GetGameInstance())
        if (UKapsMusicSubsystem* Music = GetGameInstance()->GetSubsystem<UKapsMusicSubsystem>())
            Music->PlayMusic(Track, bPersistAcrossLevels);
}
