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

`Unsolved` → `InProgress` (first step, failure or `StartPuzzle`) → `Solved`. Failure is an event, not a state: wrong answers stay recoverable (GDD §12.2). `ResetPuzzle` returns to `Unsolved`.

## Events

| Event | When |
| --- | --- |
| `OnStateChanged(Puzzle, New, Old)` | Every state change. |
| `OnStepCompleted(Puzzle, StepID)` | A required step is accepted. |
| `OnPuzzleSolved(Puzzle)` | Solved. Also activates `SolvedMemory` through the Memory Echo subsystem if set. |
| `OnPuzzleFailed(Puzzle, FailedAttempts, PressureDelta)` | `Fail()` or an out-of-order step. Completed steps reset afterwards if `bResetStepsOnFailure`. |
| `OnStepsReset(Puzzle)` | Steps cleared by a failure, `ResetSteps` or `ResetPuzzle`; `Pieces` are back at their start. |
| `OnHintRequested(Puzzle, FailedAttempts)` | Each failure from `FailuresBeforeHint` on (0 = never). |

`PressureDelta` is `PressurePerFailure`, capped so the total stays under `MaxFailurePressure` (0 = no cap). The sentence policy (architecture §18) is 5 per failure, 15 cap, hint after 3. Each failure adds its `PressureDelta` to the emotional pressure system, and solving removes `PressureReliefOnSolve` (0 = none; for the puzzles that should calm the player). See `Docs/Tech/Emotional-Pressure-System.md`.

## Reset and recovery

Wrong answers never block progress (GDD §6, architecture §18): the puzzle recovers and the player tries again.

| Call | Steps | Failures, hint count, pressure | State | Pieces |
| --- | --- | --- | --- | --- |
| `Fail()` with `bResetStepsOnFailure` (default) | cleared | kept, +1 | `InProgress` | back to start |
| `Fail()` without it | kept | kept, +1 | `InProgress` | unchanged; return the wrong one with `ReturnToStart` |
| `ResetSteps()` | cleared | kept | unchanged (ignored once solved) | back to start |
| `ResetPuzzle()` | cleared | cleared, saved solve forgotten | `Unsolved` | back to start |

- **Order on failure:** `OnPuzzleFailed` fires first, while the wrong state is still visible (flicker, distorted sound, pressure); then the steps reset (`OnStepsReset`); then `OnHintRequested`.
- **`OnStepsReset`:** put step visuals (lit symbols, opened drawers) back to their unsolved look.
- **`Pieces`:** carryable actors that belong to the puzzle. On every steps reset each goes back to where it was when play began (its `StartingTargetActor` if set), taken out of the player's hands first if needed. A carryable on its own can do the same with `ReturnToStart`.
- **Checkpoint recovery:** when a whole section fails (e.g. maximum pressure), call `ReturnToCheckpoint` on the save subsystem; see `Docs/Tech/Game-Framework.md`.

Examples from the level docs:
- Level 1 symbols ("the sequence resets"): ordered `RequiredSteps`, `bResetStepsOnFailure` on, symbols listen to `OnStepsReset`. Built as `AWWNSSymbolSequencePuzzle`; see `Docs/Gameplay/Symbol-Door-Puzzle.md`.
- Level 3 fragments ("the fragment separates and resets"): `bResetStepsOnFailure` off; on a wrong placement call `Fail()` and `ReturnToStart` on that fragment only.
- Level 4 ("the room resets to the beginning of the argument"): `ResetPuzzle()`.

## Saving

A solved puzzle is recorded in `UMemoryTrackingSubsystem` by `PuzzleID` (so IDs must be unique across the game) and saved with the rest of progress. After a load it starts `Solved`: `IsSolved` is true from BeginPlay and `OnStateChanged` fires on the next tick, so bind to it to show the solved look. `OnPuzzleSolved` and `SolvedMemory` do not run again.

An unsolved puzzle the player has started is saved too (`bSaveProgress`, on by default): completed steps and failed attempts. After a load it starts `InProgress` with those restored. The pressure it had reported is not restored: pressure starts at 0 on every level start, so `MaxFailurePressure` caps what the puzzle adds from then on; `OnStateChanged` fires on the next tick. `OnStepCompleted` does not fire again for restored steps, so show them done with `IsStepComplete`. Turn `bSaveProgress` off when the steps depend on world state that is not saved, such as objects the player placed: the steps would come back without the objects in place. See `Docs/Tech/Game-Framework.md`.

## Not covered yet

- Inspectables spawned after the puzzle's BeginPlay are not auto-bound; call `CompleteStep` from them.
- `BP_Level1PuzzleComponent` is unchanged; it can move onto this component when its owner is ready.
