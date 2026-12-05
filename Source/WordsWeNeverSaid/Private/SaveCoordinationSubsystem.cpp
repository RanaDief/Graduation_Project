#include "SaveCoordinationSubsystem.h"

#include "Kismet/GameplayStatics.h"
#include "MemoryTrackingSubsystem.h"
#include "StoryProgressionSubsystem.h"
#include "WWNSLog.h"
#include "WWNS_SaveGame.h"

const FString USaveCoordinationSubsystem::SlotName = TEXT("Main");

void USaveCoordinationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UStoryProgressionSubsystem>();
    Collection.InitializeDependency<UMemoryTrackingSubsystem>();
}

void USaveCoordinationSubsystem::Deinitialize()
{
    bShutDown = true;
    bSaveQueued = false;
    bOpenLevelAfterLoad = false;
    Super::Deinitialize();
}

UStoryProgressionSubsystem* USaveCoordinationSubsystem::GetStory() const
{
    return GetGameInstance()->GetSubsystem<UStoryProgressionSubsystem>();
}

UMemoryTrackingSubsystem* USaveCoordinationSubsystem::GetTracking() const
{
    return GetGameInstance()->GetSubsystem<UMemoryTrackingSubsystem>();
}

void USaveCoordinationSubsystem::SaveGame()
{
    UStoryProgressionSubsystem* Story = GetStory();
    UMemoryTrackingSubsystem* Tracking = GetTracking();
    if (bShutDown || !Story || !Tracking)
    {
        return;
    }
    if (bSaving)
    {
        bSaveQueued = true;
        return;
    }
    if (bLoading)
    {
        UE_LOG(LogWWNSSave, Warning, TEXT("Save skipped: a load is in progress."));
        return;
    }

    UWWNS_SaveGame* Save = Cast<UWWNS_SaveGame>(UGameplayStatics::CreateSaveGameObject(UWWNS_SaveGame::StaticClass()));
    Story->WriteTo(*Save);
    Tracking->WriteTo(*Save);
    Save->Timestamp = FDateTime::Now();

    bSaving = true;
    UE_LOG(LogWWNSSave, Log, TEXT("Saving to slot '%s' (level %s)."), *SlotName, *Save->CurrentLevelName.ToString());
    UGameplayStatics::AsyncSaveGameToSlot(Save, SlotName, UserIndex,
        FAsyncSaveGameToSlotDelegate::CreateUObject(this, &USaveCoordinationSubsystem::HandleSaveFinished));
}

void USaveCoordinationSubsystem::HandleSaveFinished(const FString& Slot, int32 InUserIndex, bool bSuccess)
{
    bSaving = false;
    if (bShutDown)
    {
        return;
    }
    UE_LOG(LogWWNSSave, Log, TEXT("Save to '%s' %s."), *Slot, bSuccess ? TEXT("finished") : TEXT("FAILED"));
    OnSaveCompleted.Broadcast(bSuccess);

    if (bSaveQueued)
    {
        bSaveQueued = false;
        SaveGame();
    }
}

void USaveCoordinationSubsystem::LoadGame()
{
    if (bShutDown)
    {
        return;
    }
    if (IsBusy())
    {
        UE_LOG(LogWWNSSave, Warning, TEXT("Load skipped: a save or load is in progress."));
        return;
    }
    bLoading = true;
    UGameplayStatics::AsyncLoadGameFromSlot(SlotName, UserIndex,
        FAsyncLoadGameFromSlotDelegate::CreateUObject(this, &USaveCoordinationSubsystem::HandleLoadFinished));
}

void USaveCoordinationSubsystem::ContinueGame()
{
    if (!IsBusy())
    {
        bOpenLevelAfterLoad = true;
        LoadGame();
    }
}

void USaveCoordinationSubsystem::HandleLoadFinished(const FString& Slot, int32 InUserIndex, USaveGame* Loaded)
{
    bLoading = false;
    UStoryProgressionSubsystem* Story = GetStory();
    UMemoryTrackingSubsystem* Tracking = GetTracking();
    if (bShutDown || !Story || !Tracking)
    {
        return;
    }
    const bool bOpenLevel = bOpenLevelAfterLoad;
    bOpenLevelAfterLoad = false;

    const UWWNS_SaveGame* Save = Cast<UWWNS_SaveGame>(Loaded);
    if (!Save || Save->SaveVersion > UWWNS_SaveGame::CurrentVersion)
    {
        UE_LOG(LogWWNSSave, Warning, TEXT("Load from '%s' failed: %s."), *Slot,
            Save ? TEXT("saved by a newer version") : TEXT("no readable save"));
        OnLoadCompleted.Broadcast(false);
        return;
    }

    Story->ReadFrom(*Save);
    Tracking->ReadFrom(*Save);
    UE_LOG(LogWWNSSave, Log, TEXT("Loaded '%s' from %s (level %s)."), *Slot,
        *Save->Timestamp.ToString(), *Save->CurrentLevelName.ToString());
    OnLoadCompleted.Broadcast(true);

    if (bOpenLevel)
    {
        if (Save->CurrentLevelName.IsNone())
        {
            UE_LOG(LogWWNSSave, Warning, TEXT("Continue: the save has no level to open."));
            return;
        }
        UGameplayStatics::OpenLevel(GetGameInstance(), Save->CurrentLevelName);
    }
}

void USaveCoordinationSubsystem::StartNewGame()
{
    if (UStoryProgressionSubsystem* Story = GetStory())
    {
        Story->ResetProgress();
    }
    if (UMemoryTrackingSubsystem* Tracking = GetTracking())
    {
        Tracking->ResetProgress();
    }
    UE_LOG(LogWWNSSave, Log, TEXT("New game: progress cleared."));
}

bool USaveCoordinationSubsystem::DoesSaveExist() const
{
    return UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex);
}

bool USaveCoordinationSubsystem::DeleteSave()
{
    return !IsBusy() && UGameplayStatics::DeleteGameInSlot(SlotName, UserIndex);
}
