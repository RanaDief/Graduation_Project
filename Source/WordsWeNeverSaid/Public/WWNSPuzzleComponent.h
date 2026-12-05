#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WWNSPuzzleComponent.generated.h"

class UMemoryEchoDataAsset;
class UWWNSPuzzleComponent;

/** GDD §12.2: puzzle state is explicit. A failure is an event, not a state: wrong answers stay recoverable. */
UENUM(BlueprintType)
enum class EWWNSPuzzleState : uint8
{
    Unsolved,
    InProgress,
    Solved
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
    FOnPuzzleStateChanged,
    UWWNSPuzzleComponent*, Puzzle,
    EWWNSPuzzleState, NewState,
    EWWNSPuzzleState, OldState);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnPuzzleStepCompleted,
    UWWNSPuzzleComponent*, Puzzle,
    FName, StepID);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnPuzzleSolved,
    UWWNSPuzzleComponent*, Puzzle);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
    FOnPuzzleFailed,
    UWWNSPuzzleComponent*, Puzzle,
    int32, FailedAttempts,
    float, PressureDelta);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnPuzzleStepsReset,
    UWWNSPuzzleComponent*, Puzzle);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnPuzzleHintRequested,
    UWWNSPuzzleComponent*, Puzzle,
    int32, FailedAttempts);

/**
 * Reusable puzzle state and result events. Docs/Gameplay/Puzzle-Component.md.
 *
 * Add it to the actor that owns a puzzle (or subclass it in Blueprint) and
 * drive it with CompleteStep, Fail and Solve. It only tracks state and
 * broadcasts results; what a result does (memories, doors, distortion,
 * pressure) is up to whoever listens.
 *
 *   CompleteStep(ID) -> OnStepCompleted -> (all RequiredSteps done) -> Solve
 *   Fail()           -> OnPuzzleFailed(attempts, pressure delta)
 *                    -> (bResetStepsOnFailure) ResetSteps -> OnHintRequested
 *   ResetSteps()     -> steps cleared, Pieces back to their start -> OnStepsReset
 *   ResetPuzzle()    -> ResetSteps + failures cleared -> Unsolved
 *   Solve()          -> OnPuzzleSolved -> SolvedMemory (Memory Echo subsystem)
 *   Every state change also fires OnStateChanged.
 *
 * Solved puzzles are recorded in UMemoryTrackingSubsystem by PuzzleID. A puzzle
 * already solved in the save starts Solved: IsSolved is true from BeginPlay,
 * and OnStateChanged fires on the next tick so the level can show it solved.
 * OnPuzzleSolved and SolvedMemory do not run again.
 *
 * With bSaveProgress, an unsolved puzzle's steps and failures are restored
 * the same way: it starts InProgress, OnStateChanged fires on the next tick,
 * and IsStepComplete tells which steps to show done. OnStepCompleted does not
 * fire again for restored steps.
 */
UCLASS(Blueprintable, ClassGroup = (WWNS), meta = (BlueprintSpawnableComponent))
class WORDSWENEVERSAID_API UWWNSPuzzleComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UWWNSPuzzleComponent();

    // --- Setup -------------------------------------------------------------

    /**
     * Identifies this puzzle to story, progression and save systems, e.g.
     * "L1_HospitalClues". Must be unique in the game: a solved puzzle is saved
     * by this ID and starts Solved after a load.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle")
    FName PuzzleID;

    /**
     * Steps that solve the puzzle, e.g. clue IDs or placement slots. Leave
     * empty for puzzles that decide on their own when to call Solve (such as
     * a sentence checked on submit).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle")
    TArray<FName> RequiredSteps;

    /** Steps must be completed in the listed order; a step out of order counts as a failure. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle")
    bool bStepsMustBeInOrder = false;

    /** Solve automatically once every required step is complete. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle")
    bool bSolveWhenAllStepsComplete = true;

    /**
     * Complete a step whenever the player first inspects an object whose
     * Inspectable ClueID matches it. Covers inspectables already in the level
     * when play begins.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle")
    bool bCompleteStepsFromInspectedClues = true;

    // --- Failure -----------------------------------------------------------

    /**
     * Recovery from a wrong answer: the sequence starts over (ResetSteps), so
     * the player can try again. Turn off to keep correct steps and recover
     * only the wrong piece, e.g. by calling ReturnToStart on it.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle|Failure")
    bool bResetStepsOnFailure = true;

    /**
     * Carryable objects that belong to this puzzle. Whenever its steps reset
     * they go back to where they started, out of the player's hands if need
     * be, so no piece is left stuck in a wrong place.
     */
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Puzzle|Failure")
    TArray<TObjectPtr<AActor>> Pieces;

    /** Pressure reported with each failure, for the emotional pressure system. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle|Failure", meta = (ClampMin = "0.0"))
    float PressurePerFailure = 0.0f;

    /** Total pressure this puzzle may report across all failures. 0 = no cap. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle|Failure", meta = (ClampMin = "0.0"))
    float MaxFailurePressure = 0.0f;

    /** Fire OnHintRequested on this failure and every one after it. 0 = never. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle|Failure", meta = (ClampMin = "0"))
    int32 FailuresBeforeHint = 0;

    /**
     * Save completed steps and failures of the unsolved puzzle, and restore
     * them after a load. Turn off when the steps depend on world state that is
     * not saved, e.g. objects the player placed: the steps would come back
     * without the objects in place.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle")
    bool bSaveProgress = true;

    // --- Results -----------------------------------------------------------

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle|Result", meta = (ClampMin = "0.0"))
    float PressureReliefOnSolve = 0.0f;

    /** Optional memory to activate, from the owner's location, when the puzzle is solved. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle|Result")
    TObjectPtr<UMemoryEchoDataAsset> SolvedMemory;

    UPROPERTY(BlueprintAssignable, Category = "Puzzle|Events")
    FOnPuzzleStateChanged OnStateChanged;

    UPROPERTY(BlueprintAssignable, Category = "Puzzle|Events")
    FOnPuzzleStepCompleted OnStepCompleted;

    UPROPERTY(BlueprintAssignable, Category = "Puzzle|Events")
    FOnPuzzleSolved OnPuzzleSolved;

    /** A wrong answer. PressureDelta is already capped by MaxFailurePressure. */
    UPROPERTY(BlueprintAssignable, Category = "Puzzle|Events")
    FOnPuzzleFailed OnPuzzleFailed;

    UPROPERTY(BlueprintAssignable, Category = "Puzzle|Events")
    FOnPuzzleHintRequested OnHintRequested;

    /**
     * Completed steps were cleared (after a failure, ResetSteps or
     * ResetPuzzle) and Pieces are back at their start. Put step visuals, such
     * as lit symbols, back to their unsolved look here.
     */
    UPROPERTY(BlueprintAssignable, Category = "Puzzle|Events")
    FOnPuzzleStepsReset OnStepsReset;

    // --- Actions -----------------------------------------------------------

    /** Unsolved -> InProgress. Completing a step or failing also starts the puzzle. */
    UFUNCTION(BlueprintCallable, Category = "Puzzle")
    void StartPuzzle();

    /** Returns true if the step was accepted (new, required, and in order when that matters). */
    UFUNCTION(BlueprintCallable, Category = "Puzzle")
    bool CompleteStep(FName StepID);

    /** Report a wrong answer. Ignored once solved. */
    UFUNCTION(BlueprintCallable, Category = "Puzzle")
    void Fail();

    /** Mark the puzzle solved. Ignored if it already is. */
    UFUNCTION(BlueprintCallable, Category = "Puzzle")
    void Solve();

    /**
     * Start the sequence over without counting a failure: clears completed
     * steps and returns Pieces. Failures (and so hints) are kept. Ignored once
     * solved.
     */
    UFUNCTION(BlueprintCallable, Category = "Puzzle")
    void ResetSteps();

    /**
     * Back to Unsolved as if never touched: ResetSteps, plus failures and
     * reported pressure cleared. Also forgets a saved solve.
     */
    UFUNCTION(BlueprintCallable, Category = "Puzzle")
    void ResetPuzzle();

    // --- Queries -----------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "Puzzle")
    EWWNSPuzzleState GetState() const { return State; }

    UFUNCTION(BlueprintPure, Category = "Puzzle")
    bool IsSolved() const { return State == EWWNSPuzzleState::Solved; }

    UFUNCTION(BlueprintPure, Category = "Puzzle")
    bool IsStepComplete(FName StepID) const { return CompletedSteps.Contains(StepID); }

    UFUNCTION(BlueprintPure, Category = "Puzzle")
    const TArray<FName>& GetCompletedSteps() const { return CompletedSteps; }

    UFUNCTION(BlueprintPure, Category = "Puzzle")
    int32 GetFailedAttempts() const { return FailedAttempts; }

    /** Completed required steps / required steps, 0..1. 1 when solved. */
    UFUNCTION(BlueprintPure, Category = "Puzzle")
    float GetProgress() const;

protected:

    virtual void BeginPlay() override;

private:

    void SetState(EWWNSPuzzleState NewState);

    /** Take a saved solve or saved progress, if any. */
    void RestoreSavedState();

    /** Keep the tracking subsystem's copy of this puzzle's progress current. */
    void RecordProgress() const;

    /** Clear steps, return Pieces, fire OnStepsReset. */
    void ClearSteps();
    class UMemoryTrackingSubsystem* GetTracking() const;
    class UWWNSEmotionalPressureSubsystem* GetPressure() const;
    void BindInspectedClues();

    UFUNCTION()
    void HandleClueInspected(AActor* InspectedActor, FName ClueID);

    EWWNSPuzzleState State = EWWNSPuzzleState::Unsolved;
    TArray<FName> CompletedSteps;
    int32 FailedAttempts = 0;
    float ReportedFailurePressure = 0.0f;
};
