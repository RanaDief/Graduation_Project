#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SaveCoordinationSubsystem.generated.h"

class USaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnSaveOperationCompleted,
    bool, bSuccess);

/**
 * The only code that touches the save file (architecture §21). Saving gathers
 * UStoryProgressionSubsystem and UMemoryTrackingSubsystem into a
 * UWWNS_SaveGame and writes it in the background; loading pushes it back.
 *
 * Save at checkpoints and level transitions (AWWNS_GameMode::CompleteLevel
 * does the latter). The main menu's Continue calls ContinueGame.
 */
UCLASS()
class WORDSWENEVERSAID_API USaveCoordinationSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UPROPERTY(BlueprintAssignable, Category = "Save")
    FOnSaveOperationCompleted OnSaveCompleted;

    UPROPERTY(BlueprintAssignable, Category = "Save")
    FOnSaveOperationCompleted OnLoadCompleted;

    /**
     * Snapshot progress now and write it in the background. The snapshot is
     * taken before this returns, so it is safe to open another level straight
     * after. A save requested while one is writing runs when it finishes.
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void SaveGame();

    /** Read the save into the progression subsystems. Does not change level. */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void LoadGame();

    /** Load, then open the saved level. */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void ContinueGame();

    /**
     * Recovery when a section fails, e.g. at maximum pressure (Emotional-
     * Pressure.md): reload the last save and reopen its level, so the player
     * retries from the checkpoint with what was saved there kept. With no save
     * yet, restart the current level: solved puzzles and memories stay, started
     * puzzles start over.
     */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void ReturnToCheckpoint();

    /** Clear progress for a new game. The save file stays until the next save overwrites it. */
    UFUNCTION(BlueprintCallable, Category = "Save")
    void StartNewGame();

    UFUNCTION(BlueprintPure, Category = "Save")
    bool DoesSaveExist() const;

    UFUNCTION(BlueprintCallable, Category = "Save")
    bool DeleteSave();

    UFUNCTION(BlueprintPure, Category = "Save")
    bool IsBusy() const { return bSaving || bLoading; }

private:

    void HandleSaveFinished(const FString& Slot, int32 UserIndex, bool bSuccess);
    void HandleLoadFinished(const FString& Slot, int32 UserIndex, USaveGame* Loaded);

    static const FString SlotName;
    static constexpr int32 UserIndex = 0;

    class UStoryProgressionSubsystem* GetStory() const;
    class UMemoryTrackingSubsystem* GetTracking() const;

    /** Set on shutdown: a write that finishes later must not start another or touch state. */
    bool bShutDown = false;
    bool bSaving = false;
    bool bSaveQueued = false;
    bool bReturnAfterSave = false;
    bool bLoading = false;
    bool bOpenLevelAfterLoad = false;
};
