# Level exit

How a level ends: the player uses a door, the screen fades out, the level is marked complete and saved. Level 1 is the first user: the living-room door at the end of the corridor (`Docs/Levels/Level-01-Hospital.md`, "Level Ending").

| Asset | |
| --- | --- |
| `Source/.../WWNSLevelExit.h` | The C++ actor, `AWWNSLevelExit`. |
| `Content/Blueprints/Progression/BP_L1_LivingRoomEntrance` | Blueprint child with the Level 1 values. Placed in `L_Level1_Corridor` as `L1_LivingRoomEntrance`, in front of the living-room door. |

The actor is an invisible box with a `UWWNSInteractableComponent`, so it uses the same interaction system as every other usable object: the player looks at it within range, sees the prompt and presses Interact. It has no mesh of its own; place it just in front of the door it stands for.

## Properties

| Property | Level 1 value | |
| --- | --- | --- |
| **Required Flags** | `L1_CorridorUnlocked` | Story flags that must all be set before the exit works. Empty = always works. |
| **Refused Line**, **Refused Speaker** | empty | Subtitle shown when the player tries the exit too early. Empty = nothing is shown. |
| **Fade Seconds** | 3 | Length of the fade. |
| **Hold Seconds** | 1 | Time the screen stays faded before the level is completed. |
| **Fade Color** | black | |
| **Completed Flag** | `L1_Complete` | Story flag set when the fade has finished. None = not recorded. |
| **Next Level** | empty | The level to open. It becomes the level **Continue** opens. |
| **Level When No Next Level** | `L_MainMenu` | Opened after the fade while **Next Level** is empty. It does not change the level **Continue** opens. |

The prompt ("Open") is on the Interactable component. The size of the box is on the Interaction Volume component.

## Sequence

1. The player presses Interact on the exit.
2. Any required flag missing: the refused line is shown, `OnExitRefused` fires and nothing else happens. The exit stays usable.
3. Otherwise the exit turns itself off, the player's input and the HUD are turned off, the camera fades out and `OnExitStarted` fires. Bind the level's last effects (light changes, sound) to this event.
4. After **Fade Seconds** plus **Hold Seconds**: **Completed Flag** is set, `AWWNS_GameMode::CompleteLevel` saves and opens **Next Level**, and `OnExitFinished` fires.
5. With no **Next Level**, **Level When No Next Level** is opened instead.

A Blueprint can also start the exit with **Try Exit**, for example from a trigger volume, and read **Can Exit**, **Get Missing Flags**, **Is Exiting** and **Has Exited**.

## Level 1, until Level 2 exists

There is no Level 2 map yet, so `BP_L1_LivingRoomEntrance` has no **Next Level** and returns to the main menu. The save then still points at the Level 1 map, with `L1_Complete` set: **Continue** reopens Level 1. Set **Next Level** on the Blueprint when the Level 2 map exists.

`L1_CorridorUnlocked` is set by `BP_L1_ProgressionController` when the room door has opened (`Docs/Gameplay/Level-Progression.md`). The corridor map has no room door, so the instance placed in `L_Level1_Corridor` has its **Required Flags** emptied to make the map playable on its own. Reset that property to the Blueprint's default when the corridor is attached to the room.

## Tests

Automation tests `WordsWeNeverSaid.LevelExit.*`, in `Source/WordsWeNeverSaid/Private/Tests/WWNSLevelExitTests.cpp`:
- refused while a required flag is missing, with one of two flags set as well; the exit stays usable and nothing is recorded
- used through the interaction interface with the flag set: starts once, cannot be used again, the completed flag is set only after the fade and the hold, finishes once
- no conditions and no fade: finishes at once, records no flag

```text
UnrealEditor-Cmd WordsWeNeverSaid.uproject -ExecCmds="Automation RunTests WordsWeNeverSaid.LevelExit; Quit" -unattended -nullrhi
```

The automation tests run without a game mode, so they never save. The in-game script does:

```text
UnrealEditor WordsWeNeverSaid.uproject /Game/WordsWeNeverSaid/Maps/Development/L_Level1_Corridor -game -RenderOffscreen -ExecCmds="py Tools/level_exit_ingame_test.py"
```

It writes `Saved/LevelExitTest/results.json` and deletes the save it made. Do not run it on a machine whose save you want to keep, or set `LE_KEEP_SAVE=1`.

Run in `L_Level1_Corridor` on 2026-12-07 (editor build run as a game, real move and interact input injected):

| Check | Result |
| --- | --- |
| Prompt | None from the room end of the corridor. "E Open" after walking to the door (14.1 s). |
| Exit used without `L1_CorridorUnlocked` | Refused. No fade, no flag, no save, the player can still walk. |
| Exit used with the flag | Fade starts, the prompt and the reticle disappear, move input does nothing. |
| 4 s later | `L1_Complete` set, save written to "Main" with the corridor map as the level to continue in, main menu opened. |

## Not covered yet

- The hospital "fading away" as the player approaches the door: nothing is bound to `OnExitStarted` yet.
- A refused line for Level 1.
- Level 2 as the next level.
- The pause menu and an emotional pressure collapse during the fade were not tested.
