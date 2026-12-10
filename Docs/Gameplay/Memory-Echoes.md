# Memory Echoes

## Overview

Memory Echoes are short fragments of the player's memories that appear during exploration.

They are triggered by specific objects or areas in the environment and provide small pieces of story, emotional context, puzzle clues, or atmosphere.

Memory Echoes are not collectible items. They are predefined events placed in the environment.

The system is intentionally simple so it can be implemented and reused easily across all levels.

---

## Purpose

Memory Echoes are used to:

- Provide environmental storytelling.
- Reveal small pieces of the player's memories.
- Give clues for environmental puzzles.
- Show the player's relationship with his parents.
- Connect objects with past events.
- Build the emotional atmosphere of each level.
- Gradually reveal information about the accident and the events before it.

Memory Echoes should provide information without interrupting gameplay for too long.

---

## Basic Mechanic

The basic Memory Echo interaction is:

**Interact → Echo Plays → Simple Visual Appears → Echo Ends → Continue Exploring**

The player interacts with an important object or location.

A short memory fragment is then played through audio while a simple visual representation appears.

After the Echo finishes, the player returns to normal exploration.

---

## Triggering

Memory Echoes are primarily triggered through interaction with predefined objects.

Examples:

- Interacting with a family photograph.
- Inspecting a telephone.
- Looking at the clock.
- Interacting with the father's jacket.
- Approaching a specific location.
- Inspecting an object connected to an important memory.

Each Echo should have a clearly defined trigger.

The system should not require complex detection or procedural behavior.

### Recommended Implementation

Each Echo can use a simple interaction setup:

```text
Object
    ↓
Player Interacts
    ↓
Memory Echo Trigger
    ↓
Play Audio
    ↓
Show Simple Visual
    ↓
Echo Ends```

---

## Presentation: audio, VFX, subtitle and pressure

Each memory's `UMemoryEchoDataAsset` (e.g. `DA_Level1_PositiveMemory`) has a **Memory | Presentation** group. Every field is optional; an empty field is skipped, so a memory with none of them works as before.

| Field | Type | What happens |
|---|---|---|
| `EchoAudio` | Sound (soft reference) | Plays in 2D (inside the player's head) when the memory activates; fades out over 1 s when the echo is closed. |
| `EchoVFX` | Niagara system (soft reference) | Spawned on the trigger (or the object that activated the memory); deactivated when the echo is closed, so live particles finish naturally. |
| `PressureDelta` | float | Broadcast as `OnMemoryPressureChange` on activation (negative calms). `UWWNSEmotionalPressureSubsystem` applies it (`Docs/Tech/Emotional-Pressure-System.md`). Leave it 0 for ordinary echoes: exploring memories is safe. |
| `SubtitleText` | multi-line text | Sent to the game's subtitle system ([Docs/UI/Subtitles.md](../UI/Subtitles.md)) at priority `Normal`, for the length of the audio or the time it takes to read, whichever is longer; cleared when the echo closes. |

### Flow

```text
Player interacts with AMemoryEchoTrigger
    ↓  BeginEcho: darkness starts closing in; audio and VFX start loading in the background
    ↓  (PresentationDelaySeconds, 4.5 s by default)
UMemoryEchoSubsystem::ActivateMemoryFrom(Memory, Trigger)
    ├─ OnMemoryActivated        → BP_MemoryEchoPresentationComponent shows the memory screen
    ├─ OnMemoryPressureChange   → UWWNSEmotionalPressureSubsystem
    └─ audio, VFX on the trigger, subtitle (UWWNSSubtitleSubsystem)
    ↓
Player closes the memory screen → DismissEcho
    ↓
StopPresentation: audio fades, VFX finishes, subtitle clears, assets released
```

Audio and VFX are soft references (Docs/05-Architecture-Design.md, section 15): nothing is loaded until the echo begins, and the 4.5 s lead-in hides the load.

### Using it from Blueprint

- `ActivateMemory(Memory)` still works (for example from a puzzle component). Effects are placed on the player because there is no trigger; call `StopPresentation(Memory)` when your UI closes, otherwise the audio and subtitle run out on their own and a looping VFX stays until the level changes.
- `ActivateMemoryFrom(Memory, Source)` places the VFX on `Source`.
- `PreloadPresentation(Memory)` starts loading early, for example when the player enters the room.
- Bind `OnMemoryPressureChange` on the Memory Echo subsystem to react to a memory's pressure change.
