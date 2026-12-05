#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "WWNS_SaveGame.h"
#include "MemoryTrackingSubsystem.generated.h"

class UMemoryEchoDataAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnTrackedIDAdded,
    FName, ID);

/**
 * Which memories the player has discovered and which puzzles are solved, for
 * the whole playthrough (architecture §4, §21). Memories are recorded from
 * UMemoryEchoSubsystem::OnMemoryActivated; puzzles by UWWNSPuzzleComponent
 * when solved, which also reads it back to restore solved puzzles after a load.
 */
UCLASS()
class WORDSWENEVERSAID_API UMemoryTrackingSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    UPROPERTY(BlueprintAssignable, Category = "Memory Tracking")
    FOnTrackedIDAdded OnMemoryDiscovered;

    UPROPERTY(BlueprintAssignable, Category = "Memory Tracking")
    FOnTrackedIDAdded OnPuzzleCompleted;

    UFUNCTION(BlueprintCallable, Category = "Memory Tracking")
    void MarkMemoryDiscovered(FName MemoryID);

    UFUNCTION(BlueprintPure, Category = "Memory Tracking")
    bool IsMemoryDiscovered(FName MemoryID) const { return DiscoveredMemoryIDs.Contains(MemoryID); }

    UFUNCTION(BlueprintCallable, Category = "Memory Tracking")
    void MarkPuzzleCompleted(FName PuzzleID);

    /** Used when a solved puzzle is reset. */
    UFUNCTION(BlueprintCallable, Category = "Memory Tracking")
    void ClearPuzzleCompleted(FName PuzzleID);

    UFUNCTION(BlueprintPure, Category = "Memory Tracking")
    bool IsPuzzleCompleted(FName PuzzleID) const { return CompletedPuzzleIDs.Contains(PuzzleID); }

    /** Where an unsolved puzzle has got to. UWWNSPuzzleComponent keeps this up to date. */
    void SetPuzzleProgress(FName PuzzleID, const FWWNSPuzzleProgress& Progress);
    void ClearPuzzleProgress(FName PuzzleID) { PuzzleProgress.Remove(PuzzleID); }
    void ClearAllPuzzleProgress() { PuzzleProgress.Reset(); }
    const FWWNSPuzzleProgress* FindPuzzleProgress(FName PuzzleID) const { return PuzzleProgress.Find(PuzzleID); }

    /** Forget everything, for a new game. Discovered memories can play again. */
    UFUNCTION(BlueprintCallable, Category = "Memory Tracking")
    void ResetProgress();

    void WriteTo(UWWNS_SaveGame& Save) const;
    void ReadFrom(const UWWNS_SaveGame& Save);

private:

    UFUNCTION()
    void HandleMemoryActivated(UMemoryEchoDataAsset* Memory);

    /** Tell the Memory Echo subsystem which memories must not play again. */
    void SyncPlayedMemories() const;

    TSet<FName> DiscoveredMemoryIDs;
    TSet<FName> CompletedPuzzleIDs;
    TMap<FName, FWWNSPuzzleProgress> PuzzleProgress;
};
