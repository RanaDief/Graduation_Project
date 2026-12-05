#include "MemoryTrackingSubsystem.h"

#include "MemoryEchoDataAsset.h"
#include "MemoryEchoSubsystem.h"
#include "WWNSLog.h"
#include "WWNS_SaveGame.h"

void UMemoryTrackingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    if (UMemoryEchoSubsystem* Echoes = Collection.InitializeDependency<UMemoryEchoSubsystem>())
    {
        Echoes->OnMemoryActivated.AddUniqueDynamic(this, &UMemoryTrackingSubsystem::HandleMemoryActivated);
    }
}

void UMemoryTrackingSubsystem::HandleMemoryActivated(UMemoryEchoDataAsset* Memory)
{
    if (Memory)
    {
        MarkMemoryDiscovered(Memory->MemoryID);
    }
}

void UMemoryTrackingSubsystem::MarkMemoryDiscovered(FName MemoryID)
{
    if (MemoryID.IsNone() || DiscoveredMemoryIDs.Contains(MemoryID))
    {
        return;
    }
    DiscoveredMemoryIDs.Add(MemoryID);
    UE_LOG(LogWWNSMemory, Log, TEXT("Memory discovered: %s"), *MemoryID.ToString());
    OnMemoryDiscovered.Broadcast(MemoryID);
}

void UMemoryTrackingSubsystem::MarkPuzzleCompleted(FName PuzzleID)
{
    if (PuzzleID.IsNone() || CompletedPuzzleIDs.Contains(PuzzleID))
    {
        return;
    }
    CompletedPuzzleIDs.Add(PuzzleID);
    PuzzleProgress.Remove(PuzzleID);
    UE_LOG(LogWWNSPuzzle, Log, TEXT("Puzzle completed: %s"), *PuzzleID.ToString());
    OnPuzzleCompleted.Broadcast(PuzzleID);
}

void UMemoryTrackingSubsystem::ClearPuzzleCompleted(FName PuzzleID)
{
    CompletedPuzzleIDs.Remove(PuzzleID);
}

void UMemoryTrackingSubsystem::SetPuzzleProgress(FName PuzzleID, const FWWNSPuzzleProgress& Progress)
{
    if (!PuzzleID.IsNone() && !CompletedPuzzleIDs.Contains(PuzzleID))
    {
        PuzzleProgress.Add(PuzzleID, Progress);
    }
}

void UMemoryTrackingSubsystem::ResetProgress()
{
    DiscoveredMemoryIDs.Reset();
    CompletedPuzzleIDs.Reset();
    PuzzleProgress.Reset();
    SyncPlayedMemories();
}

void UMemoryTrackingSubsystem::WriteTo(UWWNS_SaveGame& Save) const
{
    Save.DiscoveredMemoryIDs = DiscoveredMemoryIDs.Array();
    Save.CompletedPuzzleIDs = CompletedPuzzleIDs.Array();
    Save.PuzzleProgress = PuzzleProgress;
}

void UMemoryTrackingSubsystem::ReadFrom(const UWWNS_SaveGame& Save)
{
    DiscoveredMemoryIDs = TSet<FName>(Save.DiscoveredMemoryIDs);
    CompletedPuzzleIDs = TSet<FName>(Save.CompletedPuzzleIDs);
    PuzzleProgress = Save.PuzzleProgress;
    SyncPlayedMemories();
}

void UMemoryTrackingSubsystem::SyncPlayedMemories() const
{
    if (UMemoryEchoSubsystem* Echoes = GetGameInstance()->GetSubsystem<UMemoryEchoSubsystem>())
    {
        Echoes->SetPlayedMemories(DiscoveredMemoryIDs.Array());
    }
}
