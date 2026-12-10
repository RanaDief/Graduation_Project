# Emotional Pressure: escalation and recovery test

ClickUp task: "Test pressure escalation and death/recovery rules". Tested on 2026-12-06 against `Development` at `073ed3a`, on Linux, editor build run as a game (`-game`).

**Result: the rules work as written, but the game does not yet meet the design.** Thresholds, the collapse and the return to the checkpoint all behave as `Emotional-Pressure-System.md` describes. Two things the design requires are missing: there is no warning before the collapse, and nothing in Level 1 can raise pressure past 15.

## What was run

| Run | Map | What it covers |
| --- | --- | --- |
| Automation tests `WordsWeNeverSaid.Pressure.*` | empty test world | 4 of 4 pass: stages and events, puzzle failure and solve, memory activation, collapse and level start |
| In-game, default settings | `L_Development` | thresholds, player control at each stage, collapse without a save, collapse with a save, a second collapse straight after |
| In-game, default settings | `L_SymbolDoorTest` | the same, plus pressure from the real symbol-door puzzle failing |
| In-game, "Return To Checkpoint At Maximum" off | `L_Development` | 100 only escalates |

The in-game runs use `Tools/pressure_ingame_test.py`. It sets pressure through the subsystem, injects the real `IA_Move` input to see whether the player can walk, and reads the HUD flag, the save subsystem and the log. Pressure was set directly, not earned through play.

## Thresholds: pass

| Value set | Stage |
| --- | --- |
| 0, 39, 39.9 | Low |
| 40, 55, 69, 69.9 | Medium |
| 70, 85, 99, 99.9 | High |
| 100 | Maximum |

Going back down gives the same boundaries: 69.9 is Medium, 39.9 is Low. These match the approved ranges (0–39, 40–69, 70–99, 100).

## Failure response: pass

Measured in both maps, three collapses each.

| Check | Result |
| --- | --- |
| Reaching 100 starts the collapse | yes, every time |
| Player input during the collapse | blocked: 0 cm moved with move input held (about 70 cm in the same time before and after) |
| HUD during the collapse | hidden |
| Pressure changes during the collapse | ignored: a reduction of 50 left it at 100 |
| Fade | half dark at 1.0 s, black at 1.9 s |
| Time from 100 to the level reloading | 2.0 s |
| With no save | the current level restarts (log: "No checkpoint saved yet: restarting") |
| With a save | the save is loaded and its level reopened (log: "Returning to the last checkpoint", "Loaded 'Main'") |
| After the reload | pressure 0, stage Low, HUD shown, player walks normally |
| A second collapse straight after the first | same behaviour |
| Switch off | 100 is reached, no fade, no reload, the player keeps control, and reducing by 10 gives High |

## Findings

### 1. No warning cues exist (fails GDD §6.5)

GDD §6.5 says the critical state must be "clearly signaled" and that a reset needs a warning. `Emotional-Pressure.md` lists flicker, distortion, breathing and heartbeat for Medium and High.

None of that is built. No Blueprint, map or C++ class listens to the pressure events. At 55 and at 99 the room looks and sounds the same as at 0, and the first thing the player notices is the fade at 100.

The only way to see pressure today is the debug command `wwns.Pressure.Debug 1`.

### 2. Level 1 cannot reach Medium, so the collapse is unreachable in play

| Source in Level 1 | Pressure |
| --- | --- |
| Symbol-door puzzle (`L1_SymbolDoor`) | +5 per failure, capped at 15 in total: 5, 10, 15, then no more |
| Solving the symbol-door puzzle | relieves 0 |
| `DA_Level1_PositiveMemory`, `DA_Level1_FamilyPhotoEcho` | 0 |
| Distorted-area volume | not built |

The most a player can reach is 15, well inside Low (0–39). Medium, High and the collapse cannot happen without the debug commands. That is safe for an introductory level, and it also means the system has no effect on play yet.

### 3. Checkpoint placement decides how much a collapse costs

The collapse returns to the last save. The only place the game saves is level completion (`AWWNS_GameMode`, when a level is completed); no Blueprint or map calls the save subsystem. So today a collapse always sends the player back to the start of the current level. Once pressure can reach 100, each level needs a save before its high-pressure section, or the failure will repeat more than `Emotional-Pressure.md` intends ("the checkpoint system prevents Pressure from creating excessive repetition").

## Not tested

- A collapse while the memory screen, subtitles or the pause menu are open. The curtain and focus handling for those are described in `Emotional-Pressure-System.md` and were not exercised here.
- A packaged build. All runs used the editor executable in game mode.
- Windows.
- Feel and fairness with real players. This needs the cues from finding 1 first.

## Decisions needed from the team

1. Who builds the first warning cues, and which ones come first. Light flicker and a heartbeat at High would cover the GDD's "clearly signaled".
2. Whether Level 1 should be able to reach Medium at all, and if so from what.
3. Where the checkpoints go in each level.

## Running it again

```text
UnrealEditor WordsWeNeverSaid.uproject /Game/WordsWeNeverSaid/Maps/Development/L_SymbolDoorTest -game -RenderOffscreen -windowed -unattended -ExecCmds="py <repo>/Tools/pressure_ingame_test.py"
```

Results are written to `Saved/PressureTest/results.json`. The script creates a save in slot `Main` and deletes it at the end, so do not run it on a machine whose save you want to keep.

For the switch-off case, set `PT_MODE=switchoff` in the environment and add:

```text
"-ini:Game:[/Script/WordsWeNeverSaid.WWNSPressureSettings]:bReturnToCheckpointAtMaximum=False"
```

When reading automation test output from the command line, use `Saved/Logs/WordsWeNeverSaid.log`. The console output is cut off when the process exits and can hide the last test's result.
