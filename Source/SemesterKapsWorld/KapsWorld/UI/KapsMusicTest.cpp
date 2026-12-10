#if WITH_DEV_AUTOMATION_TESTS
#include "KapsWorld/UI/KapsMusicSubsystem.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKapsMusicVolumeTest, "KapsWorld.Audio.MusicVolume", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKapsMusicVolumeTest::RunTest(const FString& Parameters)
{
    float PreviousVolume = 1.f;
    const bool bHadVolume = GConfig->GetFloat(TEXT("KapsWorld.Audio"), TEXT("MusicVolume"), PreviousVolume, GGameUserSettingsIni);
    UGameInstance* Game = NewObject<UGameInstance>();
    UKapsMusicSubsystem* Music = NewObject<UKapsMusicSubsystem>(Game);
    Music->SetMusicVolume(0.35f);
    float SavedVolume = -1.f;
    TestTrue(TEXT("Volume is saved"), GConfig->GetFloat(TEXT("KapsWorld.Audio"), TEXT("MusicVolume"), SavedVolume, GGameUserSettingsIni));
    TestTrue(TEXT("Saved value matches"), FMath::IsNearlyEqual(SavedVolume, 0.35f));
    Music->SetMusicVolume(2.f);
    TestEqual(TEXT("Volume is clamped"), Music->GetMusicVolume(), 1.f);
    if (bHadVolume) GConfig->SetFloat(TEXT("KapsWorld.Audio"), TEXT("MusicVolume"), PreviousVolume, GGameUserSettingsIni);
    else GConfig->RemoveKey(TEXT("KapsWorld.Audio"), TEXT("MusicVolume"), GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
    return true;
}
#endif
