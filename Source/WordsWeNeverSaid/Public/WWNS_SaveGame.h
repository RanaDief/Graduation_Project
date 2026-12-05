#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "WWNS_SaveGame.generated.h"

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

    /** Player decisions and stats by key. */
    UPROPERTY()
    TMap<FName, FString> Decisions;

    UPROPERTY()
    FDateTime Timestamp;
};
