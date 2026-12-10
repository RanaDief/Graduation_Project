#include "WWNSPuzzleComponent.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "MemoryEchoSubsystem.h"
#include "MemoryTrackingSubsystem.h"
#include "TimerManager.h"
#include "WWNSEmotionalPressureSubsystem.h"
#include "UObject/UObjectIterator.h"
#include "WWNSCarryableComponent.h"
#include "WWNSInspectableComponent.h"
#include "WWNSLog.h"

UWWNSPuzzleComponent::UWWNSPuzzleComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UWWNSPuzzleComponent::BeginPlay()
{
    Super::BeginPlay();

    RestoreSavedState();
    if (IsSolved())
    {
        return;
    }

    if (bCompleteStepsFromInspectedClues && RequiredSteps.Num() > 0)
    {
        BindInspectedClues();
    }
}

void UWWNSPuzzleComponent::RestoreSavedState()
{
    const UMemoryTrackingSubsystem* Tracking = GetTracking();
    if (!Tracking || PuzzleID.IsNone())
    {
        return;
    }

    if (Tracking->IsPuzzleCompleted(PuzzleID))
    {
        CompletedSteps = RequiredSteps;
        State = EWWNSPuzzleState::Solved;
        UE_LOG(LogWWNSPuzzle, Log, TEXT("Puzzle '%s' restored as solved."), *PuzzleID.ToString());
    }
    else if (const FWWNSPuzzleProgress* Progress = bSaveProgress ? Tracking->FindPuzzleProgress(PuzzleID) : nullptr)
    {
        // Only steps this puzzle still asks for, in case the level changed since the save.
        CompletedSteps.Reset();
        for (const FName& Step : Progress->CompletedSteps)
        {
            if (RequiredSteps.Num() == 0 || RequiredSteps.Contains(Step))
            {
                CompletedSteps.AddUnique(Step);
            }
        }
        FailedAttempts = Progress->FailedAttempts;
        ReportedFailurePressure = 0.0f;
        State = EWWNSPuzzleState::InProgress;
        UE_LOG(LogWWNSPuzzle, Log, TEXT("Puzzle '%s' restored in progress: %d/%d steps, %d failed attempts."),
            *PuzzleID.ToString(), CompletedSteps.Num(), RequiredSteps.Num(), FailedAttempts);
    }
    else
    {
        return;
    }

    // The state is set at once, so it is right in every BeginPlay. The event
    // waits a tick: the owner's Blueprint BeginPlay, where listeners usually
    // bind, runs after this one.
    const EWWNSPuzzleState Restored = State;
    GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Restored]()
    {
        if (State == Restored)
        {
            OnStateChanged.Broadcast(this, Restored, EWWNSPuzzleState::Unsolved);
        }
    }));
}

void UWWNSPuzzleComponent::RecordProgress() const
{
    UMemoryTrackingSubsystem* Tracking = GetTracking();
    if (!Tracking || PuzzleID.IsNone() || !bSaveProgress || IsSolved())
    {
        return;
    }
    if (State == EWWNSPuzzleState::Unsolved)
    {
        Tracking->ClearPuzzleProgress(PuzzleID);
        return;
    }

    FWWNSPuzzleProgress Progress;
    Progress.CompletedSteps = CompletedSteps;
    Progress.FailedAttempts = FailedAttempts;
    Progress.ReportedFailurePressure = ReportedFailurePressure;
    Tracking->SetPuzzleProgress(PuzzleID, Progress);
}

void UWWNSPuzzleComponent::BindInspectedClues()
{
    const UWorld* World = GetWorld();
    for (TObjectIterator<UWWNSInspectableComponent> It; It; ++It)
    {
        UWWNSInspectableComponent* Inspectable = *It;
        if (Inspectable->GetWorld() == World
            && !Inspectable->ClueID.IsNone()
            && RequiredSteps.Contains(Inspectable->ClueID))
        {
            Inspectable->OnInspected.AddUniqueDynamic(this, &UWWNSPuzzleComponent::HandleClueInspected);
        }
    }
}

void UWWNSPuzzleComponent::HandleClueInspected(AActor* InspectedActor, FName ClueID)
{
    CompleteStep(ClueID);
}

void UWWNSPuzzleComponent::StartPuzzle()
{
    if (State == EWWNSPuzzleState::Unsolved)
    {
        SetState(EWWNSPuzzleState::InProgress);
        RecordProgress();
    }
}

bool UWWNSPuzzleComponent::CompleteStep(FName StepID)
{
    if (IsSolved() || StepID.IsNone() || CompletedSteps.Contains(StepID))
    {
        return false;
    }

    if (RequiredSteps.Num() > 0 && !RequiredSteps.Contains(StepID))
    {
        UE_LOG(LogWWNSPuzzle, Warning, TEXT("Puzzle '%s': step '%s' is not one of its RequiredSteps."),
            *PuzzleID.ToString(), *StepID.ToString());
        return false;
    }

    StartPuzzle();

    if (bStepsMustBeInOrder && RequiredSteps.IsValidIndex(CompletedSteps.Num())
        && RequiredSteps[CompletedSteps.Num()] != StepID)
    {
        UE_LOG(LogWWNSPuzzle, Log, TEXT("Puzzle '%s': step '%s' out of order."),
            *PuzzleID.ToString(), *StepID.ToString());
        Fail();
        return false;
    }

    CompletedSteps.Add(StepID);
    RecordProgress();
    UE_LOG(LogWWNSPuzzle, Log, TEXT("Puzzle '%s': step '%s' complete (%d/%d)."),
        *PuzzleID.ToString(), *StepID.ToString(), CompletedSteps.Num(), RequiredSteps.Num());
    OnStepCompleted.Broadcast(this, StepID);

    // A listener may have solved or reset the puzzle in the meantime.
    if (bSolveWhenAllStepsComplete && !IsSolved() && RequiredSteps.Num() > 0)
    {
        bool bAllDone = true;
        for (const FName& Required : RequiredSteps)
        {
            bAllDone &= CompletedSteps.Contains(Required);
        }
        if (bAllDone)
        {
            Solve();
        }
    }
    return true;
}

void UWWNSPuzzleComponent::Fail()
{
    if (IsSolved())
    {
        return;
    }

    StartPuzzle();
    ++FailedAttempts;

    float PressureDelta = PressurePerFailure;
    if (MaxFailurePressure > 0.0f)
    {
        PressureDelta = FMath::Clamp(MaxFailurePressure - ReportedFailurePressure, 0.0f, PressureDelta);
    }
    ReportedFailurePressure += PressureDelta;
    RecordProgress();

    UE_LOG(LogWWNSPuzzle, Log, TEXT("Puzzle '%s': failed attempt %d (pressure +%.1f)."),
        *PuzzleID.ToString(), FailedAttempts, PressureDelta);
    // Feedback first, while the wrong state is still visible; then recover.
    OnPuzzleFailed.Broadcast(this, FailedAttempts, PressureDelta);
    if (PressureDelta > 0.0f)
    {
        if (UWWNSEmotionalPressureSubsystem* Pressure = GetPressure())
        {
            Pressure->AddPressure(PressureDelta, PuzzleID);
        }
    }

    if (bResetStepsOnFailure && !IsSolved())
    {
        ClearSteps();
        RecordProgress();
    }

    if (FailuresBeforeHint > 0 && FailedAttempts >= FailuresBeforeHint && !IsSolved())
    {
        OnHintRequested.Broadcast(this, FailedAttempts);
    }
}

void UWWNSPuzzleComponent::Solve()
{
    if (IsSolved())
    {
        return;
    }

    SetState(EWWNSPuzzleState::Solved);
    UE_LOG(LogWWNSPuzzle, Log, TEXT("Puzzle '%s' solved after %d failed attempts."),
        *PuzzleID.ToString(), FailedAttempts);
    if (UMemoryTrackingSubsystem* Tracking = GetTracking())
    {
        Tracking->MarkPuzzleCompleted(PuzzleID);
    }
    OnPuzzleSolved.Broadcast(this);
    if (PressureReliefOnSolve > 0.0f)
    {
        if (UWWNSEmotionalPressureSubsystem* Pressure = GetPressure())
        {
            Pressure->ReducePressure(PressureReliefOnSolve, PuzzleID);
        }
    }

    if (SolvedMemory)
    {
        const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
        if (UMemoryEchoSubsystem* Memories = GameInstance ? GameInstance->GetSubsystem<UMemoryEchoSubsystem>() : nullptr)
        {
            Memories->ActivateMemoryFrom(SolvedMemory, GetOwner());
        }
    }
}

void UWWNSPuzzleComponent::ClearSteps()
{
    CompletedSteps.Reset();
    for (AActor* Piece : Pieces)
    {
        if (UWWNSCarryableComponent* Carryable = Piece ? Piece->FindComponentByClass<UWWNSCarryableComponent>() : nullptr)
        {
            Carryable->ReturnToStart();
        }
    }
    UE_LOG(LogWWNSPuzzle, Log, TEXT("Puzzle '%s': steps reset."), *PuzzleID.ToString());
    OnStepsReset.Broadcast(this);
}

void UWWNSPuzzleComponent::ResetSteps()
{
    if (IsSolved())
    {
        return;
    }
    ClearSteps();
    RecordProgress();
}

void UWWNSPuzzleComponent::ResetPuzzle()
{
    if (UMemoryTrackingSubsystem* Tracking = GetTracking())
    {
        Tracking->ClearPuzzleCompleted(PuzzleID);
        Tracking->ClearPuzzleProgress(PuzzleID);
    }
    FailedAttempts = 0;
    ReportedFailurePressure = 0.0f;
    SetState(EWWNSPuzzleState::Unsolved);
    ClearSteps();
}

float UWWNSPuzzleComponent::GetProgress() const
{
    if (IsSolved())
    {
        return 1.0f;
    }
    if (RequiredSteps.Num() == 0)
    {
        return 0.0f;
    }
    int32 Done = 0;
    for (const FName& Required : RequiredSteps)
    {
        Done += CompletedSteps.Contains(Required) ? 1 : 0;
    }
    return static_cast<float>(Done) / RequiredSteps.Num();
}

void UWWNSPuzzleComponent::SetState(EWWNSPuzzleState NewState)
{
    if (State == NewState)
    {
        return;
    }
    const EWWNSPuzzleState OldState = State;
    State = NewState;
    OnStateChanged.Broadcast(this, NewState, OldState);
}

UMemoryTrackingSubsystem* UWWNSPuzzleComponent::GetTracking() const
{
    const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    return GameInstance ? GameInstance->GetSubsystem<UMemoryTrackingSubsystem>() : nullptr;
}

UWWNSEmotionalPressureSubsystem* UWWNSPuzzleComponent::GetPressure() const
{
    const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    return GameInstance ? GameInstance->GetSubsystem<UWWNSEmotionalPressureSubsystem>() : nullptr;
}
