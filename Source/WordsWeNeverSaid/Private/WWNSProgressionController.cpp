#include "WWNSProgressionController.h"

#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "SaveCoordinationSubsystem.h"
#include "StoryProgressionSubsystem.h"
#include "TimerManager.h"
#include "WWNSLog.h"
#include "WWNSPuzzleComponent.h"
#include "WWNSSymbolSequencePuzzle.h"

AWWNSProgressionController::AWWNSProgressionController()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AWWNSProgressionController::BeginPlay()
{
    Super::BeginPlay();

    if (!SymbolPuzzle)
    {
        UE_LOG(LogWWNSProgression, Warning, TEXT("Progression controller %s has no Symbol Puzzle."), *GetName());
        return;
    }
    if (UWWNSPuzzleComponent* Puzzle = SymbolPuzzle->GetPuzzle())
    {
        Puzzle->OnPuzzleSolved.AddDynamic(this, &AWWNSProgressionController::HandlePuzzleSolved);
    }
    SymbolPuzzle->OnDoorOpened.AddDynamic(this, &AWWNSProgressionController::HandleDoorOpened);

    // The puzzle restores its saved state in its own BeginPlay, which may run
    // after this one: read it a tick later.
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
    {
        SyncWithPuzzle();
    }));
}

void AWWNSProgressionController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (SymbolPuzzle)
    {
        if (UWWNSPuzzleComponent* Puzzle = SymbolPuzzle->GetPuzzle())
        {
            Puzzle->OnPuzzleSolved.RemoveAll(this);
        }
        SymbolPuzzle->OnDoorOpened.RemoveAll(this);
    }
    Super::EndPlay(EndPlayReason);
}

bool AWWNSProgressionController::IsDoorOpened() const
{
    const UStoryProgressionSubsystem* Story = GetStory();
    return Story && !DoorOpenedFlag.IsNone() && Story->HasStoryFlag(DoorOpenedFlag);
}

UStoryProgressionSubsystem* AWWNSProgressionController::GetStory() const
{
    const UGameInstance* GameInstance = GetGameInstance();
    return GameInstance ? GameInstance->GetSubsystem<UStoryProgressionSubsystem>() : nullptr;
}

void AWWNSProgressionController::SetFlag(FName Flag) const
{
    UStoryProgressionSubsystem* Story = GetStory();
    if (Story && !Flag.IsNone() && !Story->HasStoryFlag(Flag))
    {
        Story->SetStoryFlag(Flag);
    }
}

void AWWNSProgressionController::SyncWithPuzzle()
{
    // A save made before these flags existed still has the puzzle solved and
    // the door open: record them, without the events or a new save.
    if (!SymbolPuzzle)
    {
        return;
    }
    const UWWNSPuzzleComponent* Puzzle = SymbolPuzzle->GetPuzzle();
    if (Puzzle && Puzzle->IsSolved())
    {
        SetFlag(PuzzleSolvedFlag);
    }
    if (SymbolPuzzle->IsDoorOpen())
    {
        SetFlag(DoorOpenedFlag);
    }
}

void AWWNSProgressionController::HandlePuzzleSolved(UWWNSPuzzleComponent* Puzzle)
{
    UE_LOG(LogWWNSProgression, Log, TEXT("%s: symbol puzzle solved."), *GetName());
    SetFlag(PuzzleSolvedFlag);
    OnPuzzleSolved.Broadcast(this);
}

void AWWNSProgressionController::HandleDoorOpened(AWWNSSymbolSequencePuzzle* Puzzle)
{
    UE_LOG(LogWWNSProgression, Log, TEXT("%s: door open."), *GetName());
    SetFlag(DoorOpenedFlag);
    OnDoorOpened.Broadcast(this);

    if (bSaveWhenDoorOpens)
    {
        if (USaveCoordinationSubsystem* Saves = GetGameInstance() ? GetGameInstance()->GetSubsystem<USaveCoordinationSubsystem>() : nullptr)
        {
            Saves->SaveGame();
        }
    }
}
