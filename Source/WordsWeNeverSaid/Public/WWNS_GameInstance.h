#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "WWNS_GameInstance.generated.h"

/**
 * The game's GameInstance (architecture §4). BP_GameInstance derives from it.
 *
 * Kept deliberately empty: persistent state lives in GameInstance subsystems,
 * which Unreal creates alongside it and keeps across level loads:
 *
 *   UStoryProgressionSubsystem  current level, story flags, decisions
 *   UMemoryTrackingSubsystem    discovered memories, completed puzzles
 *   USaveCoordinationSubsystem  reads and writes the save file
 *
 * Add a subsystem for new persistent state rather than fields here.
 */
UCLASS()
class WORDSWENEVERSAID_API UWWNS_GameInstance : public UGameInstance
{
    GENERATED_BODY()

public:

    virtual void Init() override;
};
