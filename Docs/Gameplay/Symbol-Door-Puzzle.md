# Symbol Door Puzzle

The Level 1 main puzzle (`Docs/Levels/Level-01-Hospital.md`, Phase 2): three symbols appear on the locked hospital door and must be touched in the order **Memory → Accident → Coma** (Photo = before, Clock = accident, Bracelet = coma).

It is built from three C++ classes on top of `UWWNSPuzzleComponent` (`Docs/Gameplay/Puzzle-Component.md`), so any level can reuse it with another sequence.

| Class | What it is |
| --- | --- |
| `AWWNSPuzzleSymbol` | One symbol. The player aims at it and presses Interact. It only reports the press and shows a state. |
| `AWWNSSymbolSequencePuzzle` | The controller. Owns the puzzle component, checks the order, drives the symbols and opens the door. |
| `UWWNSSymbolPuzzleConfig` | Data asset with the sequence, pressure, timings, voice lines and sounds. |

Level 1 assets:

| Asset | |
| --- | --- |
| `Content/Data/Puzzles/DA_L1_SymbolPuzzleConfig` | Puzzle ID `L1_SymbolDoor`, sequence `Symbol_Memory`, `Symbol_Accident`, `Symbol_Coma`. |
| `Content/Blueprints/Puzzles/BP_L1_SymbolPuzzleController` | Blueprint child of the controller with that config. |
| `Content/WordsWeNeverSaid/Maps/Development/L_SymbolDoorTest` | Grey-box test room: door, three symbols, controller, and a trigger that plays the positive memory. |

It is not placed in `L_Development` yet.

## Rules

| Situation | What happens |
| --- | --- |
| Before the reveal | Symbols are hidden, have no collision and cannot be focused. |
| Reveal | When `RevealMemory` (the Level 1 positive memory) is activated, or `RevealSymbols` is called. `OnSymbolsRevealed` fires. If the memory already played, or the puzzle was already started in the save, they start revealed. |
| Correct symbol | Stays lit (`Active`). `CorrectSound` plays. A lit symbol cannot be pressed again. |
| Wrong symbol | It flickers (`Rejected`) for `RejectSeconds`, `WrongSound` plays, the sequence resets and pressure rises by `PressurePerFailure` (total capped at `MaxFailurePressure`). No symbol can be pressed until the flicker ends; lit symbols stay shown until then. |
| Symbol not in the sequence | Counts as a wrong symbol, so decoys work. |
| Solved | All symbols show `Connected`, `SolvedSound` plays, `SolvedLines` are shown as subtitles one after another, then the door opens. `OnDoorOpened` fires when it is fully open. |
| After solving | Symbols cannot be used. A solved save starts with the door open and nothing replays. |

Clue IDs (`FamilyPhoto`, `FrozenClock`, `Bracelet`) are not the symbol step IDs, and the controller turns the component's clue binding off: inspecting a clue never counts as a door attempt.

With Reduce Flashing on (`UWWNSGameUserSettings`), a wrong symbol shows the rejected colour steadily for the same time.

## Setting it up in a level

1. Place three `WWNSPuzzleSymbol` actors on the door. The label faces the actor's +X. Set **Step ID** and **Label** on each. Attach them to the door actor so they move with it.
2. Place `BP_L1_SymbolPuzzleController` (or the C++ class with a **Config**). Set **Symbols**, **Door**, and how the door opens: **Door Open Offset** (in the door's own axes), **Door Open Rotation**, **Door Open Seconds**.
3. The door can be any actor. It is made movable when play starts.

Each symbol must be its own actor: the interaction trace uses the first interactable it finds on an actor.

The symbol's look is a placeholder: a plate, a text label and a point light. Colours and glow are properties on the symbol; replace the look in a Blueprint child by binding **On State Changed**.

## Config

| Property | Level 1 value | |
| --- | --- | --- |
| `PuzzleID` | `L1_SymbolDoor` | Saved by this ID; must be unique. |
| `Sequence` | Memory, Accident, Coma | Step IDs in order. |
| `RevealMemory` | `DA_Level1_PositiveMemory` | Empty = revealed from the start. |
| `PressurePerFailure` / `MaxFailurePressure` | 5 / 15 | Not tuned. The level doc asks for a small penalty and says Level 1 should not normally reach 100. |
| `RejectSeconds` | 0.8 | Flicker and input lock. |
| `SolvedLines` | "Just listen...", "I don't want to...", 1 s of silence | Text, speaker and seconds per line; an empty line is a pause. |
| `CorrectSound`, `WrongSound`, `SolvedSound` | empty | No audio assets exist yet. |

## Saving and pressure

Progress is saved by the puzzle component: lit symbols and failed attempts come back after a load, and a solved puzzle comes back solved with the door open. `OnPuzzleSolved`, the voice lines and `OnDoorOpened` do not fire again.

A wrong symbol that pushes pressure to 100 starts the normal collapse (`Docs/Tech/Emotional-Pressure-System.md`): the game returns to the last save, or restarts the level with puzzle progress cleared when there is none. The reveal memory stays played, so the symbols are visible again.

## Tests

Automation tests `WordsWeNeverSaid.SymbolDoor.*` (`Source/WordsWeNeverSaid/Private/Tests/WWNSSymbolDoorTests.cpp`), driven through the symbols' Interact:
- every press order
- wrong symbol first and second, presses during the flicker, Reduce Flashing
- re-pressing a lit symbol, pressure per failure and its cap, a decoy symbol
- reveal by memory and by hand, clue inspection ignored
- voice lines, door timing and movement, reset
- restore with one lit, two lit and solved
- a wrong symbol at high pressure
- missing config, symbols or door

```text
UnrealEditor-Cmd WordsWeNeverSaid.uproject -ExecCmds="Automation RunTests WordsWeNeverSaid.SymbolDoor; Quit" -unattended -nullrhi
```

Test worlds need `InitializeActorsForPlay` first: Unreal drops events sent to actors in a world that has not been initialised (`WWNSTestGame.h`).

## Not covered yet

- No audio: the argument fragment is subtitles only, and the three sound slots are empty.
- Placeholder look: no symbol art, no "symbols connect" effect beyond a colour change.
- The corridor and level ending after the door.
- "The symbols gradually become clearer as the player investigates" (`01-Game-Overview.md`): they appear all at once after the positive memory, as the level doc describes.
- The reveal happens when the memory starts, not when its screen is closed.
