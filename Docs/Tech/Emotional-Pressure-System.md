# Emotional Pressure System

`UWWNSEmotionalPressureSubsystem` (C++, `Source/WordsWeNeverSaid/Public/WWNSEmotionalPressureSubsystem.h`) keeps the player's emotional pressure, 0 to 100, and announces changes. Design: GDD §6.5, `Docs/Gameplay/Emotional-Pressure.md`; architecture §12–13.

It is a game-instance subsystem, not a `UEmotionalPressureComponent` on the player as first planned; the team approved this, and architecture §12 now describes the subsystem. Lighting, audio, distortion and UI all listen to it, and none of it is about the player's body. The function and event names are the ones from architecture §12–13.

It only keeps the value. **Effects are not part of it**: each environment, audio or UI piece binds to the events and decides how to react, so one state drives every effect consistently (GDD §12.2).

## Stages

| Stage | Range | Meaning |
| --- | --- | --- |
| Low | 0–39 | stable |
| Medium | 40–69 | uncomfortable |
| High | 70–99 | unstable |
| Maximum | 100 | overload: the sequence collapses |

These four are the ones `Emotional-Pressure.md` defines, with its thresholds, and architecture §12 uses them too. They replace five stage names planned earlier (Calm, Uneasy, Distressed, Critical, Collapse): Collapse is `IsCollapsing` here, not a stage. Tune them in **Project Settings › Game › Emotional Pressure** (`UWWNSPressureSettings`, saved to `DefaultGame.ini`).

## What changes pressure

| Source | How |
| --- | --- |
| Memory | A `UMemoryEchoDataAsset` with a non-zero `PressureDelta` applies it when the memory plays (negative calms). Ordinary echoes leave it 0: exploring is safe. |
| Puzzle failure | `UWWNSPuzzleComponent::Fail` adds its `PressureDelta` (`PressurePerFailure`, capped by `MaxFailurePressure`). |
| Puzzle solved | `UWWNSPuzzleComponent::Solve` removes `PressureReliefOnSolve` (default 0). |
| Anything else | `AddPressure(Amount, Source)` / `ReducePressure(Amount, Source)` / `SetPressure(Value, Source)` from Blueprint or C++. |

Get it in Blueprint with **Get Game Instance Subsystem › WWNS Emotional Pressure Subsystem**. `Source` is a free name (puzzle ID, memory ID, trigger name) that ends up in the events and the log.

The design doc's amounts ("small", "moderate", "large") are not set yet. Every source defaults to 0 until the team tunes it.

## Events

| Event | When |
| --- | --- |
| `OnPressureChanged(NewPressure, OldPressure, Source)` | Every change of the value. |
| `OnPressureThresholdReached(NewStage, OldStage)` | The stage changed, up or down. Dropping from High straight to Low is one event. |
| `OnPressureCritical` | Pressure reached 100. Fires once each time it gets there. |

Getters: `GetCurrentPressure`, `GetPressureAlpha` (0–1, handy for material and audio parameters), `GetStage`, `IsCollapsing`.

Effects should scale with the player's accessibility settings: `DistortionIntensity` and `bReduceFlashing` in `UWWNSGameUserSettings` (GDD §11.2).

## Maximum pressure

With **Return To Checkpoint At Maximum** on (the default, as `Emotional-Pressure.md` describes):

```text
pressure reaches 100
  -> OnPressureCritical
  -> the screen and sound fade out over Collapse Fade Seconds (2 s)
  -> USaveCoordinationSubsystem::ReturnToCheckpoint
     (reload the last save, or restart the level if there is none)
  -> the level starts: pressure 0
```

While collapsing, further changes are ignored, the player's input is disabled and the HUD (reticle, prompts) is hidden. A black curtain above every screen (memory screen, subtitles, menus) fades in with the camera fade, so open screens go dark too. It takes mouse and keyboard focus, so nothing under it can be clicked or confirmed. A reload brings input and the HUD back with the new level and drops the curtain. The in-place recovery below restores them, leaves open screens as they were and returns keyboard focus to the widget that had it. If the level never reloads, for example because there is neither a save nor a current level, the fade is undone and pressure goes back to 0 after 5 s.

With the switch off, 100 only escalates: `OnPressureCritical` fires and nothing reloads. GDD §6.5 leaves the failure consequence for the team to approve, so this switch is that decision.

## Level start

Pressure is reset to 0 whenever a level starts: new game, Continue, a level transition and a checkpoint return. It is not saved. A puzzle's `MaxFailurePressure` cap starts again too, so a puzzle restored from a save can add up to its cap to the new level's pressure. A level that should begin uneasy calls `SetPressure` from its level Blueprint.

## Debug (not in Shipping)

| Console command | |
| --- | --- |
| `wwns.Pressure.Debug 1` | Value and stage on screen (and in the log); `0` hides it. |
| `wwns.Pressure.Add 20` | Add (negative calms). |
| `wwns.Pressure.Set 75` | Set. |
| `wwns.Pressure.Reset` | 0 and cancel a collapse. |

Log category: `LogWWNSPressure`.

## Tests

Automation tests `WordsWeNeverSaid.Pressure.*` (`Source/WordsWeNeverSaid/Private/Tests/`):
- stages and events
- a real puzzle failing and solving
- real memories activating
- collapse, then the level-start reset

The shared test game and settings helpers are in `WWNSTestGame.h`. Run them from **Session Frontend › Automation**, or headless:

```text
UnrealEditor-Cmd WordsWeNeverSaid.uproject -ExecCmds="Automation RunTests WordsWeNeverSaid.Pressure; Quit" -unattended -nullrhi
```

## Not covered yet

- No effects: lights, post-process distortion, breathing and heartbeat audio still have to be built on the events. There are no audio assets yet.
- Pressure from "remaining inside a distorted area too long" (`Emotional-Pressure.md`) needs a volume that calls `AddPressure` over time.
- Amounts per memory and puzzle are not tuned.
