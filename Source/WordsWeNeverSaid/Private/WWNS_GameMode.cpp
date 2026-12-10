#include "WWNS_GameMode.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "SaveCoordinationSubsystem.h"
#include "StoryProgressionSubsystem.h"
#include "WWNSLog.h"

void AWWNS_GameMode::StartPlay()
{
    if (UStoryProgressionSubsystem* Story = GetGameInstance()->GetSubsystem<UStoryProgressionSubsystem>())
    {
        Story->SetCurrentLevel(GetLevelName());
    }
    Super::StartPlay();
}

FName AWWNS_GameMode::GetLevelName() const
{
    return FName(UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName()));
}

void AWWNS_GameMode::CompleteLevel(TSoftObjectPtr<UWorld> NextLevel)
{
    if (bLevelCompleted)
    {
        return;
    }
    bLevelCompleted = true;

    const FName LevelName = GetLevelName();
    UE_LOG(LogWWNSProgression, Log, TEXT("Level complete: %s -> %s"),
        *LevelName.ToString(), NextLevel.IsNull() ? TEXT("(none)") : *NextLevel.GetLongPackageName());
    OnLevelCompleted.Broadcast(LevelName);

    UGameInstance* GameInstance = GetGameInstance();
    UStoryProgressionSubsystem* Story = GameInstance->GetSubsystem<UStoryProgressionSubsystem>();
    if (Story && !NextLevel.IsNull())
    {
        Story->SetCurrentLevel(FName(NextLevel.GetLongPackageName()));
    }
    if (USaveCoordinationSubsystem* Saves = GameInstance->GetSubsystem<USaveCoordinationSubsystem>())
    {
        Saves->SaveGame();
    }

    if (!NextLevel.IsNull())
    {
        UGameplayStatics::OpenLevelBySoftObjectPtr(this, NextLevel);
    }
}
