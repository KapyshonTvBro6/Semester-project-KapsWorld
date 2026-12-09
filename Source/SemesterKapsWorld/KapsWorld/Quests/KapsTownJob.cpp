#include "KapsWorld/Quests/KapsTownJob.h"
#include "KapsWorld/Quests/KapsSideQuestSubsystem.h"
#include "KapsWorld/Dungeon/KapsDungeonDaySubsystem.h"
#include "KapsWorld/Loot/KapsLootSubsystem.h"
#include "GameFramework/Character.h"
#include "Components/ChildActorComponent.h"

int32 UKapsSideQuestSubsystem::GetJobSeed()
{
    if (!JobSeed) JobSeed = FMath::RandRange(1,MAX_int32-1);
    return JobSeed;
}

void UKapsSideQuestSubsystem::RestoreJobs(const TMap<FName,FKapsJobProgress>& Saved,int32 Seed)
{
    Jobs = Saved;
    JobSeed = Seed;
}

FKapsJobProgress UKapsSideQuestSubsystem::PrepareJob(const FKapsJob& Job)
{
    if (Job.Id.IsNone()) return {};
    if (const auto* Existing = Jobs.Find(Job.Id)) return *Existing;
    FRandomStream Random(GetJobSeed() ^ FCrc::StrCrc32(*Job.Id.ToString()));
    auto& Info=Jobs.Add(Job.Id);
    Info.Day=Random.RandRange(FMath::Max(1,Job.FirstDay),FMath::Max3(1,Job.FirstDay,Job.LastDay));
    Info.Silver=Random.RandRange(FMath::Max(1,Job.MinSilver),FMath::Max3(1,Job.MinSilver,Job.MaxSilver));
    Info.Goal=FMath::Max(1,Job.Objectives);
    Info.ToolId=Job.ToolId;
    return Info;
}

bool UKapsSideQuestSubsystem::AcceptJob(const FKapsJob& Job)
{
    const auto Info=PrepareJob(Job);
    if (Info.Day != GetGameInstance()->GetSubsystem<UKapsDungeonDaySubsystem>()->GetDay() || Info.Stage != EKapsJobStage::Unaccepted) return false;
    Jobs.FindChecked(Job.Id).Stage=EKapsJobStage::Active;
    if (!Info.ToolId.IsNone()) GetGameInstance()->GetSubsystem<UKapsLootSubsystem>()->AddWeapon(Info.ToolId);
    return true;
}

bool UKapsSideQuestSubsystem::HasToolEquipped(ACharacter* Player,FName ToolId) const
{
    if (!Player || !Player->IsPlayerControlled() || ToolId.IsNone()) return false;
    const auto* Field=FindFProperty<FObjectPropertyBase>(Player->GetClass(),TEXT("EquippedWeapon"));
    auto* Mount=Field ? Cast<UChildActorComponent>(Field->GetObjectPropertyValue_InContainer(Player)) : nullptr;
    auto* Weapon=Mount ? Mount->GetChildActor() : nullptr;
    const auto* Loot=GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
    return Weapon && Weapon->GetClass()->IsChildOf(LoadClass<AActor>(nullptr,TEXT("/Game/Weapons/Melee/BP_Sword.BP_Sword_C"))) &&
        Loot->GetActiveSword()==ToolId && Loot->GetWeaponIds().Contains(ToolId);
}

bool UKapsSideQuestSubsystem::RecordObjective(FName Id)
{
    auto* Info=Jobs.Find(Id);
    if (!Info || Info->Stage!=EKapsJobStage::Active) return false;
    if (++Info->Progress >= Info->Goal) Info->Stage=EKapsJobStage::Ready;
    return true;
}

bool UKapsSideQuestSubsystem::ClaimJob(FName Id)
{
    auto* Info=Jobs.Find(Id);
    if (!Info || Info->Stage!=EKapsJobStage::Ready) return false;
    Info->Stage=EKapsJobStage::Paid;
    if (GetGameInstance()->GetSubsystem<UKapsLootSubsystem>()->GrantSilver(Info->Silver)) return true;
    Jobs.FindChecked(Id).Stage=EKapsJobStage::Ready;
    return false;
}

