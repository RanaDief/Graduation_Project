#include "StoryProgressionSubsystem.h"

#include "WWNSLog.h"
#include "WWNS_SaveGame.h"

void UStoryProgressionSubsystem::SetCurrentLevel(FName LevelName)
{
    if (CurrentLevel == LevelName)
    {
        return;
    }
    CurrentLevel = LevelName;
    UE_LOG(LogWWNSProgression, Log, TEXT("Current level: %s"), *LevelName.ToString());
    OnCurrentLevelChanged.Broadcast(LevelName);
}

void UStoryProgressionSubsystem::SetStoryFlag(FName Flag)
{
    if (Flag.IsNone() || StoryFlags.Contains(Flag))
    {
        return;
    }
    StoryFlags.Add(Flag);
    UE_LOG(LogWWNSProgression, Log, TEXT("Story flag set: %s"), *Flag.ToString());
    OnStoryFlagChanged.Broadcast(Flag, true);
}

void UStoryProgressionSubsystem::ClearStoryFlag(FName Flag)
{
    if (StoryFlags.Remove(Flag) > 0)
    {
        UE_LOG(LogWWNSProgression, Log, TEXT("Story flag cleared: %s"), *Flag.ToString());
        OnStoryFlagChanged.Broadcast(Flag, false);
    }
}

void UStoryProgressionSubsystem::SetDecision(FName Key, const FString& Value)
{
    if (!Key.IsNone())
    {
        Decisions.Add(Key, Value);
        UE_LOG(LogWWNSProgression, Log, TEXT("Decision %s = %s"), *Key.ToString(), *Value);
    }
}

bool UStoryProgressionSubsystem::GetDecision(FName Key, FString& Value) const
{
    if (const FString* Found = Decisions.Find(Key))
    {
        Value = *Found;
        return true;
    }
    Value.Reset();
    return false;
}

void UStoryProgressionSubsystem::ResetProgress()
{
    CurrentLevel = NAME_None;
    StoryFlags.Reset();
    Decisions.Reset();
}

void UStoryProgressionSubsystem::WriteTo(UWWNS_SaveGame& Save) const
{
    Save.CurrentLevelName = CurrentLevel;
    Save.StoryFlags = StoryFlags.Array();
    Save.Decisions = Decisions;
}

void UStoryProgressionSubsystem::ReadFrom(const UWWNS_SaveGame& Save)
{
    CurrentLevel = Save.CurrentLevelName;
    StoryFlags = TSet<FName>(Save.StoryFlags);
    Decisions = Save.Decisions;
}
