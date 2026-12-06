# Level progression

How a level's door puzzle becomes story progress. Level 1 is the first user (`Docs/Levels/Level-01-Hospital.md`, "Puzzle Completion").

The symbol door (`Docs/Gameplay/Symbol-Door-Puzzle.md`) owns its own state: lit symbols, solved, door open. `AWWNSProgressionController` listens to it and records what happened as story flags in `UStoryProgressionSubsystem`, so later steps and later levels can ask whether it happened, and it saves a checkpoint once the door is open.

| Asset | |
| --- | --- |
| `Source/.../WWNSProgressionController.h` | The C++ actor. |
| `Content/Blueprints/Progression/BP_L1_ProgressionController` | Blueprint child with the Level 1 flags. Placed in `L_SymbolDoorTest`. Not in `L_Development` yet. |

## Properties

| Property | Level 1 value | |
| --- | --- | --- |
| **Symbol Puzzle** | `L1_SymbolPuzzleController` | The level's `AWWNSSymbolSequencePuzzle`. Set per placed instance. |
| **Puzzle Solved Flag** | `L1_SymbolDoorSolved` | Set when the last symbol is pressed. None = not recorded. |
| **Door Opened Flag** | `L1_CorridorUnlocked` | Set when the door has fully opened, after the voiced lines. None = not recorded. |
| **Save When Door Opens** | on | Saves a checkpoint (slot "Main") once the door is open. |

## Events

| Event | When |
| --- | --- |
| `OnPuzzleSolved` | The puzzle was solved this session. |
| `OnDoorOpened` | The door finished opening this session. |

Neither fires when a level loads with the puzzle already solved: a Blueprint that sets up the level's start state should read **Is Door Opened** instead, which is true once the door flag is set, now or in an earlier session.

## Sequence

1. The player presses the third symbol: the puzzle is solved. The controller sets **Puzzle Solved Flag** and fires `OnPuzzleSolved`.
2. The door controller plays the solved lines (subtitles and voices).
3. The door finishes opening. The controller sets **Door Opened Flag**, fires `OnDoorOpened` and saves.

After **Continue**, both flags come back from the save and the puzzle restores itself solved with the door open; nothing fires again and nothing is saved again.

A save made before these flags existed still restores the puzzle solved. One tick after play starts, the controller reads the puzzle's state and sets any missing flag, without events or a save. (The tick is needed because the puzzle restores its state in its own BeginPlay, which may run after the controller's.)

## Setting it up in a level

1. Place `BP_L1_ProgressionController` (or the C++ class, or another Blueprint child with that level's flags).
2. Set **Symbol Puzzle** to the level's symbol door controller.

A missing Symbol Puzzle logs a warning and the controller does nothing.

## Tests

Automation tests `WordsWeNeverSaid.Progression.*`, in `Source/WordsWeNeverSaid/Private/Tests/WWNSSymbolDoorTests.cpp`:
- flags and events in order: no flag after two symbols, the solved flag on the third, the door flag only after the voiced lines, each event once, flags kept after the controller is gone
- a door already open before the controller listens: flags recorded a tick later, no events
- a door flag already set (restored from a save): reported at once
- no flag names: events only, no flags
- no Symbol Puzzle: a warning

The tests turn the save off, so they never write the real save slot.

```text
UnrealEditor-Cmd WordsWeNeverSaid.uproject -ExecCmds="Automation RunTests WordsWeNeverSaid.Progression; Quit" -unattended -nullrhi
```

Checked in PIE on 2026-12-06 in `L_SymbolDoorTest`: the flags were set at the right moments and the save to "Main" finished; a new session then had no flags until **Continue**, after which both flags were back, the door started open, and no event or save repeated. The test save was deleted afterwards.

## Not covered yet

- Corridor access: nothing yet turns off the invisible blockers in the doorway when the door opens, or keeps them off after a load. The flow is still being agreed.
- `L_Development`: the symbol door and this controller are only in `L_SymbolDoorTest`; the corridor map is not attached to the room.
- The corridor completion (living-room door, fade to black, level complete).
- Objective tracking beyond these two flags.
