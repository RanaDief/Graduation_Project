# Pressure audio

The sounds that come in as emotional pressure rises: breathing, a low distorted bed and a heartbeat. Design: `Docs/Gameplay/Emotional-Pressure.md`, the "Audio" list of each pressure state. System: `Docs/Tech/Emotional-Pressure-System.md`.

| Asset | |
| --- | --- |
| `Source/.../WWNSPressureAudioSubsystem.h` | Game-instance subsystem. Listens to `OnPressureChanged` and plays the layers. Nothing is placed in a level. |
| `UWWNSPressureSettings` | **Project Settings › Game › Emotional Pressure › Audio**: the layers and the two fade times. Saved in `Config/DefaultGame.ini`. |
| `Content/Audio/Pressure/` | `SW_Pressure_Breathing_Loop`, `SW_Pressure_Distortion_Loop`, `SW_Pressure_Heartbeat_Loop`. Looping, sound class `SC_SFX`, so the Sound Effects and Master sliders control them. |
| `Tools/make_pressure_audio.py` | Generates the three WAV files (`python3 Tools/make_pressure_audio.py <folder>`, needs numpy). |

The three sounds are synthesized placeholders, made by the script so they carry no licence. They have been checked as waveforms and spectrograms, not by ear. Replace them with recorded or designed sounds by pointing the layers at new assets; nothing else changes.

## Layers

Each layer is silent up to **Start Pressure**, then gets louder in a straight line until **Full Pressure**. Pitch moves from **Pitch At Start** to **Pitch At Full** over the same range.

| Layer | Starts | Full | Volume at full | Pitch | Design line it covers |
| --- | --- | --- | --- | --- | --- |
| Breathing | 40 | 90 | 0.8 | 0.95 to 1.2 (faster) | Medium "louder breathing", High "heavy breathing" |
| Distortion | 40 | 100 | 0.7 | 1.0 | Medium "subtle audio distortion", Maximum "audio becomes heavily distorted" |
| Heartbeat | 60 | 100 | 1.0 | 0.95 to 1.4 (about 67 to 98 beats a minute) | High "louder heartbeat" |
| Voices | 70 | 100 | 0.6 | 1.0 | High "overlapping voices". **No sound assigned**: there are no recordings yet. |

Low pressure (0 to 39) plays nothing. Add, remove or retune layers in Project Settings; a layer with no sound is skipped.

## No sudden changes

Volume never jumps, whatever pressure does. A layer takes **Audio Rise Seconds** (4) to go from silent to its full volume and **Audio Fall Seconds** (6) to go back, so a jump from 0 to 100 still fades in over four seconds. Pitch is eased at the same rate. Nothing extra plays at maximum pressure: there is no sting on `OnPressureCritical`.

A layer's sound starts when its volume leaves zero and stops when it returns to zero. The sounds stop with the level, and pressure is 0 at every level start, so a new level begins silent. They pause with the game. During a collapse, and at a level exit, the camera fade already fades all audio, layers included.

## Trying it

In the editor or a development build, with the console:

| Command | Expect |
| --- | --- |
| `wwns.Pressure.Set 50` | Breathing and the distorted bed fade in quietly. |
| `wwns.Pressure.Set 85` | Both louder, breathing faster, the heartbeat joins. |
| `wwns.Pressure.Set 0` | Everything fades out over a few seconds. |
| `wwns.Pressure.Debug 1` | The value and stage on screen. |

`Log LogWWNSPressure` shows each layer starting and stopping.

## Tests

Automation tests `WordsWeNeverSaid.PressureAudio.*`, in `Source/WordsWeNeverSaid/Private/Tests/WWNSPressureAudioTests.cpp`:
- the layer curve: silent at and below the start, linear to full, no louder above it, pitch over the same range
- no sudden jumps: a change from 30 to 100 raises the heartbeat by at most one frame's share per frame, a quarter of the way after one of four seconds; it falls as slowly; the subsystem stops ticking once everything is silent

Run in `L_Level1_Corridor` on 2026-12-07 (editor build run as a game, with an audio device that plays to nowhere, so levels were read back from the subsystem and not listened to):

| Pressure | Result |
| --- | --- |
| 0, then 30 | Nothing playing. |
| 50, after 6 s | Breathing 0.16 and distortion 0.12, both playing. No heartbeat. |
| 85, after 6 s | Breathing 0.72, distortion 0.53, heartbeat 0.63 at pitch 1.23. |
| 95, after 6 s | Breathing 0.80, distortion 0.64, heartbeat 0.88 at pitch 1.34. |
| 0, after 9 s | All three stopped. |

## Not covered yet

- Listening. Nobody has heard the mix; the volumes above are a starting point.
- The voice layer, and the design's "distorted dialogue" at High pressure.
- "Increased environmental sounds" and "environmental noise": there is no ambience in the game yet to raise.
- Level 1 cannot reach these sounds through play: its only pressure source is the symbol door, capped at 15.
- A packaged build. The folder is in the cook list, but no package was made.
