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
    ++JobRevision;
}

FKapsJobProgress UKapsSideQuestSubsystem::PrepareJob(const FKapsJob& Job)
{
    if (Job.Id.IsNone()) return {};
    if (auto* Existing = Jobs.Find(Job.Id))
    {
        if (Job.Trees > 0 && Existing->Trees == 0 && Existing->Stage == EKapsJobStage::Active)
        {
            Existing->Trees = FMath::Clamp(Job.Trees, 1, 100);
            Existing->BundlesPerTree = FMath::Clamp(Job.BundlesPerTree, 1, 100);
            Existing->SplitsPerTree = FMath::Max(1, Job.SplitsPerTree);
            Existing->HoldSeconds = FMath::Max(.1f, Job.HoldSeconds);
            Existing->Goal = Existing->Trees * Existing->BundlesPerTree;
            Existing->Progress = FMath::Min(Existing->Progress, Existing->Goal - 1);
            Existing->Objective = Job.Objective;
            ++JobRevision;
        }
        return *Existing;
    }
    FRandomStream Random(GetJobSeed() ^ FCrc::StrCrc32(*Job.Id.ToString()));
    auto& Info=Jobs.Add(Job.Id);
    Info.Day=Random.RandRange(FMath::Max(1,Job.FirstDay),FMath::Max3(1,Job.FirstDay,Job.LastDay));
    Info.Silver=Random.RandRange(FMath::Max(1,Job.MinSilver),FMath::Max3(1,Job.MinSilver,Job.MaxSilver));
    Info.Goal=FMath::Max(1,Job.Objectives);
    Info.Trees = FMath::Clamp(Job.Trees, 0, 100);
    Info.BundlesPerTree = FMath::Clamp(Job.BundlesPerTree, 1, 100);
    Info.SplitsPerTree = FMath::Max(1, Job.SplitsPerTree);
    Info.HoldSeconds = FMath::Max(.1f, Job.HoldSeconds);
    if (Info.Trees) Info.Goal = Info.Trees * Info.BundlesPerTree;
    Info.ToolId=Job.ToolId;
    Info.Objective=Job.Objective;
    Info.DefeatTarget=Job.DefeatTarget;
    return Info;
}

bool UKapsSideQuestSubsystem::IsJobAvailable(FName Id) const
{
    const auto* Info = Jobs.Find(Id);
    return Info && Info->Stage == EKapsJobStage::Unaccepted &&
        Info->Day <= GetGameInstance()->GetSubsystem<UKapsDungeonDaySubsystem>()->GetDay();
}

bool UKapsSideQuestSubsystem::AcceptJob(const FKapsJob& Job)
{
    return AcceptJobFrom(Job, FText::GetEmpty());
}

bool UKapsSideQuestSubsystem::AcceptJobFrom(const FKapsJob& Job, const FText& Giver)
{
    PrepareJob(Job);
    if (!IsJobAvailable(Job.Id)) return false;
    auto& Info = Jobs.FindChecked(Job.Id);
    if (!Info.Trees && Job.Trees > 0)
    {
        Jobs.Remove(Job.Id);
        PrepareJob(Job);
    }
    auto& Active = Jobs.FindChecked(Job.Id);
    Active.Stage = EKapsJobStage::Active;
    Active.Giver = Giver;
    ++JobRevision;
    if (!Active.ToolId.IsNone()) GetGameInstance()->GetSubsystem<UKapsLootSubsystem>()->AddWeapon(Active.ToolId);
    return true;
}

TArray<FKapsJob> UKapsSideQuestSubsystem::GetJobOffers(const TArray<FKapsJob>& Options, int32 MaxOffers)
{
    TArray<FKapsJob> Available;
    TSet<FName> Seen;
    int32 Cycle = 0;
    bool AllPaid = true;
    for (const FKapsJob& Option : Options)
    {
        if (Option.Id.IsNone() || Seen.Contains(Option.Id)) continue;
        Seen.Add(Option.Id);
        const auto Info = PrepareJob(Option);
        if (Info.Stage == EKapsJobStage::Active || Info.Stage == EKapsJobStage::Ready) return {Option};
        AllPaid &= Info.Stage == EKapsJobStage::Paid;
        Cycle = FMath::Max(Cycle, Info.Cycle);
    }
    if (AllPaid && !Seen.IsEmpty())
    {
        for (const FName Id : Seen)
        {
            auto& Info = Jobs.FindChecked(Id);
            Info.Stage = EKapsJobStage::Unaccepted;
            Info.Progress = 0;
            Info.bCarryingWood = false;
            Info.Woodlots.Reset();
            Info.Cycle = Cycle + 1;
        }
        ++Cycle;
        ++JobRevision;
    }
    for (const FKapsJob& Option : Options)
        if (Seen.Remove(Option.Id) && IsJobAvailable(Option.Id)) Available.Add(Option);
    Available.Sort([](const FKapsJob& A, const FKapsJob& B) { return A.Id.LexicalLess(B.Id); });
    FRandomStream Random(GetJobSeed() ^ Cycle);
    for (int32 Index = Available.Num() - 1; Index > 0; --Index)
        Available.Swap(Index, Random.RandRange(0, Index));
    Available.SetNum(FMath::Min(Available.Num(), FMath::Max(1, MaxOffers)));
    return Available;
}

void UKapsSideQuestSubsystem::RecordDefeatObjective(FName Target)
{
    if (Target.IsNone()) return;
    for (auto& Entry : Jobs)
        if (Entry.Value.DefeatTarget == Target) RecordObjective(Entry.Key);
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
    ++JobRevision;
    return true;
}

bool UKapsSideQuestSubsystem::ClaimJob(FName Id)
{
    auto* Info=Jobs.Find(Id);
    if (!Info || Info->Stage!=EKapsJobStage::Ready || !CanReturnJobTool(Id)) return false;
    auto* Loot = GetGameInstance()->GetSubsystem<UKapsLootSubsystem>();
    const FName Loan = (Info->Trees > 0 || Id == TEXT("ForgeFirewood")) ? Info->ToolId : NAME_None;
    Info->Stage=EKapsJobStage::Paid;
    if (Loot->GrantSilver(Info->Silver))
    {
        if (!Loan.IsNone()) Loot->RemoveWeapon(Loan);
        ++JobRevision;
        return true;
    }
    Jobs.FindChecked(Id).Stage=EKapsJobStage::Ready;
    return false;
}

bool UKapsSideQuestSubsystem::CanReturnJobTool(FName JobId) const
{
    const auto* Info = Jobs.Find(JobId);
    if (!Info || (Info->Trees == 0 && JobId != TEXT("ForgeFirewood")) || Info->ToolId.IsNone()) return true;
    return GetGameInstance()->GetSubsystem<UKapsLootSubsystem>()->GetActiveSword() != Info->ToolId;
}

bool UKapsSideQuestSubsystem::FellTree(FName JobId, FName TreeId)
{
    auto* Info = Jobs.Find(JobId);
    if (!Info || TreeId.IsNone() || Info->Stage != EKapsJobStage::Active ||
        Info->Woodlots.Num() >= Info->Trees || Info->Woodlots.Contains(TreeId)) return false;
    Info->Woodlots.Add(TreeId).bFelled = true;
    ++JobRevision;
    return true;
}

bool UKapsSideQuestSubsystem::SplitTree(FName JobId, FName TreeId)
{
    auto* Info = Jobs.Find(JobId);
    auto* Tree = Info ? Info->Woodlots.Find(TreeId) : nullptr;
    if (!Tree || Info->Stage != EKapsJobStage::Active || Tree->Splits >= Info->SplitsPerTree) return false;
    ++Tree->Splits;
    ++JobRevision;
    return true;
}

bool UKapsSideQuestSubsystem::CollectWood(FName JobId, FName TreeId)
{
    auto* Info = Jobs.Find(JobId);
    auto* Tree = Info ? Info->Woodlots.Find(TreeId) : nullptr;
    if (!Tree || Info->Stage != EKapsJobStage::Active || Info->bCarryingWood ||
        Tree->Splits < Info->SplitsPerTree || Tree->Collected >= Info->BundlesPerTree) return false;
    for (const auto& Entry : Jobs)
        if (Entry.Value.bCarryingWood) return false;
    ++Tree->Collected;
    Info->bCarryingWood = true;
    ++JobRevision;
    return true;
}

bool UKapsSideQuestSubsystem::DeliverWood(FName JobId)
{
    auto* Info = Jobs.Find(JobId);
    if (!Info || Info->Stage != EKapsJobStage::Active || !Info->bCarryingWood) return false;
    Info->bCarryingWood = false;
    return RecordObjective(JobId);
}

