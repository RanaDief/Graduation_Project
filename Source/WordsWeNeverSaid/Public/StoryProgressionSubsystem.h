#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "StoryProgressionSubsystem.generated.h"

class UWWNS_SaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnStoryFlagChanged,
    FName, Flag,
    bool, bIsSet);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnCurrentLevelChanged,
    FName, LevelName);

/**
 * Persistent story state (architecture §4): the level the player is in, the
 * story flags that are set, and the player's decisions. Survives level loads;
 * USaveCoordinationSubsystem saves and restores it.
 */
UCLASS()
class WORDSWENEVERSAID_API UStoryProgressionSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    UPROPERTY(BlueprintAssignable, Category = "Story")
    FOnStoryFlagChanged OnStoryFlagChanged;

    UPROPERTY(BlueprintAssignable, Category = "Story")
    FOnCurrentLevelChanged OnCurrentLevelChanged;

    /** Package path of the current level. AWWNS_GameMode sets it as a level starts. */
    UFUNCTION(BlueprintCallable, Category = "Story")
    void SetCurrentLevel(FName LevelName);

    UFUNCTION(BlueprintPure, Category = "Story")
    FName GetCurrentLevel() const { return CurrentLevel; }

    UFUNCTION(BlueprintCallable, Category = "Story")
    void SetStoryFlag(FName Flag);

    UFUNCTION(BlueprintCallable, Category = "Story")
    void ClearStoryFlag(FName Flag);

    UFUNCTION(BlueprintPure, Category = "Story")
    bool HasStoryFlag(FName Flag) const { return StoryFlags.Contains(Flag); }

    UFUNCTION(BlueprintPure, Category = "Story")
    TArray<FName> GetStoryFlags() const { return StoryFlags.Array(); }

    /** Record a decision or stat, e.g. Key "L2_ForgaveFather", Value "true". */
    UFUNCTION(BlueprintCallable, Category = "Story")
    void SetDecision(FName Key, const FString& Value);

    /** @return false if no decision is recorded under Key. */
    UFUNCTION(BlueprintPure, Category = "Story")
    bool GetDecision(FName Key, FString& Value) const;

    /** Forget everything, for a new game. */
    UFUNCTION(BlueprintCallable, Category = "Story")
    void ResetProgress();

    void WriteTo(UWWNS_SaveGame& Save) const;
    void ReadFrom(const UWWNS_SaveGame& Save);

private:

    FName CurrentLevel;
    TSet<FName> StoryFlags;
    TMap<FName, FString> Decisions;
};
