# Game Framework

The core Unreal framework classes and the persistent-state subsystems, as planned in `05-Architecture-Design.md` §3–5, §21 and §23.

| Class | Blueprint | Role |
| --- | --- | --- |
| `UWWNS_GameInstance` | `Content/Core/Game/BP_GameInstance` (set in `DefaultEngine.ini`) | Lives for the whole session. Deliberately empty: persistent state lives in its subsystems. |
| `AWWNS_GameMode` | `Content/Core/Game/BP_GameMode` (default game mode) | Rules for the current level. Records the level as it starts; `CompleteLevel` runs the level transition. The menu keeps `BP_MenuGameMode`. |
| `UStoryProgressionSubsystem` | – | Current level, story flags, decisions. |
| `UMemoryTrackingSubsystem` | – | Discovered memories (recorded from `UMemoryEchoSubsystem::OnMemoryActivated`) and solved puzzles (recorded by `UWWNSPuzzleComponent`). |
| `USaveCoordinationSubsystem` | – | The only code that reads or writes the save file. |
| `UWWNS_SaveGame` | – | The data in the save file. |

Get a subsystem in Blueprint with **Get Game Instance Subsystem**.

## Level transition

Call **Complete Level** on the game mode (`Get Game Mode` → cast to `WWNS_GameMode`) with the next level:

```text
CompleteLevel(NextLevel)
  -> OnLevelCompleted
  -> current level := NextLevel
  -> SaveGame (snapshot taken now, written in the background)
  -> open NextLevel
```

Leave `NextLevel` empty for the final level: progress is saved and nothing opens, so the ending can take over from `OnLevelCompleted`.

## Saving and loading

- **Checkpoint:** call `SaveGame` on the save subsystem. Saves made while one is writing are queued.
- **Continue (main menu):** enabled when a save exists. It loads the save, restores progress and opens the saved level. If the save cannot be read, the menu comes back with Continue disabled.
- **Return to checkpoint:** `ReturnToCheckpoint` reloads the last save and reopens its level, for when a section fails (maximum pressure, Emotional-Pressure.md). If a save is being written it waits for it. With no save yet it restarts the current level, keeping solved puzzles and memories and dropping started puzzles' progress. The emotional pressure system calls it at maximum pressure (`Docs/Tech/Emotional-Pressure-System.md`).
- **New Game (main menu):** clears progress in memory. The old save file is overwritten at the next save.
- After a load, memories already discovered do not play again, solved puzzles start solved, and started puzzles keep their steps and failures (`Docs/Gameplay/Puzzle-Component.md`).

One slot (`Main`) for now. Saved files: `Saved/SaveGames/Main.sav` in the editor.

## Not covered yet

- Player position: Continue starts the saved level from its PlayerStart.
- The positions of moved or placed objects are not saved. Pressure is not saved either, by design: every level start resets it to 0.
- `DA_StoryEvent` conditions (architecture §20): story flags are stored here, but nothing evaluates story events yet.
- Multiple save slots and a save indicator in the UI.
