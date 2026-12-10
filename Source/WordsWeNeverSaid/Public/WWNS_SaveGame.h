#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "WWNS_SaveGame.generated.h"

/** Where an unsolved puzzle had got to. Solved puzzles are in CompletedPuzzleIDs instead. */
USTRUCT(BlueprintType)
struct FWWNSPuzzleProgress
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Puzzle")
    TArray<FName> CompletedSteps;

    UPROPERTY(BlueprintReadOnly, Category = "Puzzle")
    int32 FailedAttempts = 0;

    /** Pressure reported up to the save. Not restored: pressure and the cap start again at each level start. */
    UPROPERTY(BlueprintReadOnly, Category = "Puzzle")
    float ReportedFailurePressure = 0.0f;
};

/**
 * What goes into the .sav file (architecture §21). Filled and read only by
 * USaveCoordinationSubsystem; gameplay code never touches it directly.
 */
UCLASS()
class WORDSWENEVERSAID_API UWWNS_SaveGame : public USaveGame
{
    GENERATED_BODY()

public:

    /** Bump when the layout changes in a way old saves cannot be read with. */
    static constexpr int32 CurrentVersion = 1;

    UPROPERTY()
    int32 SaveVersion = CurrentVersion;

    /** Package path of the level to continue in, e.g. /Game/Levels/L_01/L_01_ConfusionDenial. */
    UPROPERTY()
    FName CurrentLevelName;

    UPROPERTY()
    TArray<FName> StoryFlags;

    UPROPERTY()
    TArray<FName> DiscoveredMemoryIDs;

    UPROPERTY()
    TArray<FName> CompletedPuzzleIDs;

    /** Unsolved puzzles the player has started, by PuzzleID. */
    UPROPERTY()
    TMap<FName, FWWNSPuzzleProgress> PuzzleProgress;

    /** Player decisions and stats by key. */
    UPROPERTY()
    TMap<FName, FString> Decisions;

    UPROPERTY()
    FDateTime Timestamp;
};
