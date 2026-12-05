# Puzzle Component

`UWWNSPuzzleComponent` (C++, `Source/WordsWeNeverSaid/Public/WWNSPuzzleComponent.h`) is the shared puzzle state and result-event component. It tracks state and broadcasts results; each puzzle's rules, feedback and consequences stay in Blueprints (architecture §16).

## Use

Add **WWNS Puzzle Component** to the actor that owns the puzzle, or make a Blueprint subclass of it. Set `PuzzleID`, then:

| Puzzle type | Setup |
| --- | --- |
| Find/inspect clues | `RequiredSteps` = the clue IDs. With `bCompleteStepsFromInspectedClues`, inspecting an object whose Inspectable `ClueID` matches completes the step. |
| Ordered placement | `RequiredSteps` in order, `bStepsMustBeInOrder`; call `CompleteStep(SlotID)` when an object is placed. |
| Submit and check (e.g. sentence) | Leave `RequiredSteps` empty; call `Solve()` or `Fail()` on submit. |

## State

`Unsolved` → `InProgress` (first step, failure or `StartPuzzle`) → `Solved`. Failure is an event, not a state: wrong answers stay recoverable (GDD §12.2). `ResetPuzzle` returns to `Unsolved`, e.g. for a checkpoint.

## Events

| Event | When |
| --- | --- |
| `OnStateChanged(Puzzle, New, Old)` | Every state change. |
| `OnStepCompleted(Puzzle, StepID)` | A required step is accepted. |
| `OnPuzzleSolved(Puzzle)` | Solved. Also activates `SolvedMemory` through the Memory Echo subsystem if set. |
| `OnPuzzleFailed(Puzzle, FailedAttempts, PressureDelta)` | `Fail()` or an out-of-order step. Completed steps reset if `bResetStepsOnFailure`. |
| `OnHintRequested(Puzzle, FailedAttempts)` | Each failure from `FailuresBeforeHint` on (0 = never). |

`PressureDelta` is `PressurePerFailure`, capped so the total stays under `MaxFailurePressure` (0 = no cap). The sentence policy (architecture §18) is 5 per failure, 15 cap, hint after 3. Nothing applies pressure yet: the pressure system binds to `OnPuzzleFailed` when it exists, as it will to `OnMemoryPressureChange`.

## Saving

A solved puzzle is recorded in `UMemoryTrackingSubsystem` by `PuzzleID` (so IDs must be unique across the game) and saved with the rest of progress. After a load it starts `Solved`: `IsSolved` is true from BeginPlay and `OnStateChanged` fires on the next tick, so bind to it to show the solved look. `OnPuzzleSolved` and `SolvedMemory` do not run again.

An unsolved puzzle the player has started is saved too (`bSaveProgress`, on by default): completed steps, failed attempts and the pressure already reported (so `MaxFailurePressure` still caps the total). After a load it starts `InProgress` with those restored; `OnStateChanged` fires on the next tick. `OnStepCompleted` does not fire again for restored steps, so show them done with `IsStepComplete`. Turn `bSaveProgress` off when the steps depend on world state that is not saved, such as objects the player placed: the steps would come back without the objects in place. See `Docs/Tech/Game-Framework.md`.

## Not covered yet

- Inspectables spawned after the puzzle's BeginPlay are not auto-bound; call `CompleteStep` from them.
- `BP_Level1PuzzleComponent` is unchanged; it can move onto this component when its owner is ready.
