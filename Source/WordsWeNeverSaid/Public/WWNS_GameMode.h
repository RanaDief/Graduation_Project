#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "WWNS_GameMode.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnLevelCompleted,
    FName, LevelName);

/**
 * Rules for the current level (architecture §5). BP_GameMode derives from it
 * and sets the player classes. Persistent progress is not kept here; it lives
 * in the GameInstance subsystems.
 *
 * As a level starts it records itself as the current level, so a checkpoint
 * save continues here. CompleteLevel runs the level transition (§23):
 * level complete -> save progress -> load the next level.
 */
UCLASS()
class WORDSWENEVERSAID_API AWWNS_GameMode : public AGameModeBase
{
    GENERATED_BODY()

public:

    virtual void StartPlay() override;

    /** Fires before the next level opens; use it for the last effects of this one. */
    UPROPERTY(BlueprintAssignable, Category = "Level")
    FOnLevelCompleted OnLevelCompleted;

    /**
     * Finish this level: save with NextLevel as the level to continue in, then
     * open it. Leave NextLevel empty for the last level: progress is saved and
     * nothing is opened. Only the first call per level does anything.
     */
    UFUNCTION(BlueprintCallable, Category = "Level")
    void CompleteLevel(TSoftObjectPtr<UWorld> NextLevel);

    /** Package path of this level without the editor's PIE prefix. */
    UFUNCTION(BlueprintPure, Category = "Level")
    FName GetLevelName() const;

private:

    bool bLevelCompleted = false;
};
