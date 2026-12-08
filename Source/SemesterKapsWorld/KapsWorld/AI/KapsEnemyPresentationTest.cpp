#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/TextRenderComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "KapsWorld/AI/KapsEnemyBase.h"
#include "KapsWorld/AI/KapsMeleeEnemy.h"
#include "KapsWorld/AI/KapsRangedEnemy.h"
#include "KapsWorld/AI/KapsDashEnemy.h"
#include "KapsWorld/AI/KapsBossEnemy.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKapsEnemyPresentationTest, "KapsWorld.Enemies.HealthAndDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKapsEnemyPresentationTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world created"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->SetGameInstance(NewObject<UGameInstance>(GEngine));
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->BeginPlay();

	const TSubclassOf<AKapsEnemyBase> Classes[] = {
		AKapsMeleeEnemy::StaticClass(), AKapsRangedEnemy::StaticClass(),
		AKapsDashEnemy::StaticClass(), AKapsBossEnemy::StaticClass()
	};
	for (const TSubclassOf<AKapsEnemyBase>& Class : Classes)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AKapsEnemyBase* Enemy = World->SpawnActor<AKapsEnemyBase>(Class, FVector(0, 0, 200), FRotator::ZeroRotator, Spawn);
		if (!TestNotNull(TEXT("Enemy spawned"), Enemy)) continue;
		UTextRenderComponent* Text = Enemy->FindComponentByClass<UTextRenderComponent>();
		if (!TestNotNull(TEXT("Every enemy type inherits health display"), Text)) continue;
		UWidgetComponent* Bar = Enemy->FindComponentByClass<UWidgetComponent>();
		if (!TestNotNull(TEXT("Every enemy type inherits a health bar"), Bar)) continue;
		TestTrue(TEXT("Health starts full"), FMath::IsNearlyEqual(Enemy->GetHealthPercent(), 1.0f));
		const FString InitialText = Text->Text.ToString();
		TestTrue(TEXT("Health is visible"), Text->IsVisible());
		TestTrue(TEXT("Health bar is visible"), Bar->IsVisible());
		Enemy->TakeDamage(13.0f, FDamageEvent(), nullptr, nullptr);
		TestTrue(TEXT("Damage updates displayed health"), Text->Text.ToString() != InitialText);
		TestFalse(TEXT("Non-lethal damage does not kill"), Enemy->IsDead());
		const FVector Start = Enemy->GetActorLocation();
		Enemy->TakeDamage(10000.0f, FDamageEvent(), nullptr, nullptr);
		TestTrue(TEXT("Lethal damage kills"), Enemy->IsDead());
		TestFalse(TEXT("Dead enemy hides health"), Text->IsVisible());
		TestFalse(TEXT("Dead enemy hides health bar"), Bar->IsVisible());
		TestFalse(TEXT("Dead enemy has no collision"), Enemy->GetActorEnableCollision());
		TestEqual(TEXT("Dead enemy cannot take more damage"), Enemy->TakeDamage(1, FDamageEvent(), nullptr, nullptr), 0.0f);
		Enemy->Tick(0.6f);
		TestTrue(TEXT("Corpse sinks down"), Enemy->GetActorLocation().Z < Start.Z);
		TestFalse(TEXT("Corpse survives midway through animation"), Enemy->IsActorBeingDestroyed());
		Enemy->Tick(0.7f);
		TestTrue(TEXT("Corpse is removed after sinking"), Enemy->IsActorBeingDestroyed());
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
