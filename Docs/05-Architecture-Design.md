# Technical Architecture — Words We Never Said

## 1. Core Development Philosophy

**Words We Never Said** uses a hybrid **C++ + Blueprint** architecture.

- **C++** is used for stable foundational systems, reusable base classes, interfaces, and complex or performance-sensitive logic.
- **Blueprints** are used for visual scripting, asset configuration, level-specific logic, puzzle implementation, and rapid iteration.
- Gameplay systems are designed to be modular to reduce coupling and Git merge conflicts.
- The Player Character remains lightweight and hosts reusable Actor Components.
- Gameplay state is separated from presentation systems such as audio, VFX, lighting, UI, and cinematics.

### Architectural Principles

1. Single Responsibility
2. Modularity
3. Low Coupling
4. Reusability
5. Data-Driven Design
6. Event-Based Communication
7. Separation of Gameplay and Presentation
8. Lightweight Player Character

---

## 2. High-Level Architecture

```text
GameInstance
    │
    ├── Persistent Story State
    ├── Save/Load Coordination
    └── Global Progression
            │
            ▼
GameMode
    │
    └── Current Level Rules / Initialization
            │
            ▼
PlayerController
    │
    ├── Input
    ├── UI Routing
    └── Camera State
            │
            ▼
PlayerCharacter
    │
    ├── Interaction Component
    ├── Inspection / Carry Components
    └── Other Modular Components
            │
            ├───────────────┐
            ▼               ▼
    Interaction System   Pressure System
            │               │
            ▼               ▼
      Interactables    Memory / Story Events
            │               │
            └───────┬───────┘
                    ▼
          Presentation Systems
       Audio / VFX / UI / Lighting
              / Cinematics
```

---

## 3. Unreal Gameplay Framework

The main Unreal gameplay classes are:

```text
AWWNS_GameInstance
AWWNS_GameMode
AWWNS_PlayerController
AWWNS_PlayerCharacter
```

Interactive objects are not a base class: they are ordinary actors with interaction components (section 8).

The naming prefix `AWWNS_` refers to **Words We Never Said**.

---

## 4. Game Instance

### Class

```text
AWWNS_GameInstance
```

### Responsibility

`AWWNS_GameInstance` manages persistent game state that must survive level transitions.

You can break your GameInstance responsibilities into three lightweight Subsystems:

UStoryProgressionSubsystem:

Responsibility: Tracks which of the 5 levels the player is on, which narrative flags are checked, and which DA_StoryEvent conditions have been met.

UMemoryTrackingSubsystem:

Responsibility: Keeps an array of which DA_MemoryEcho files the player has discovered.

USaveCoordinationSubsystem:

Responsibility: Only handles writing/reading the local .sav files to the hard drive, asking the other two subsystems for their data when it's time to save.


GameInstance
    │
    ├── UStoryProgressionSubsystem (Manages story flags & current level)
    ├── UMemoryTrackingSubsystem (Manages discovered echoes & puzzles)
    └── USaveCoordinationSubsystem (Handles disk read/writes)

### Important Rule

`GameInstance` should contain **persistent game state**, not level-specific gameplay rules.

---

## 5. Game Mode

### Class

```text
AWWNS_GameMode
```

### Responsibility

`GameMode` handles rules and initialization for the **current level**.

Examples:

- Level initialization
- Player spawning
- Current-level rules
- Level-specific setup
- Starting conditions

### Important Rule

`GameMode` should **not** be responsible for persistent story progression.

Persistent progression belongs to `AWWNS_GameInstance`.

---

## 6. Player Controller

### Class

```text
AWWNS_PlayerController
```

### Responsibilities

- Player input routing and context switching via UE5 Enhanced Input
- UI routing and cursor management
- Camera state management (blending between player camera and inspection view targets)
- Input mode switching (Game Only vs. Game & UI)
- First-person exploration state
- Fixed-camera or inspection state
- Interaction input forwarding

### Enhanced Input Architecture

The Player Controller leverages UE5's **Enhanced Input** subsystem (`UEnhancedInputLocalPlayerSubsystem`) to handle state-based input mapping cleanly without boolean flags in tick functions:

- **`IMC_Default` (Priority 0):** Exploration controls (WASD movement, camera look, jump, interact).
- **`IMC_Inspection` (Priority 1):** Inspection controls (object rotation, zoom, release/put down). When entering inspection mode, `IMC_Inspection` is pushed at a higher priority (or replaces `IMC_Default`), remapping mouse delta to object rotation.
- **`IMC_Puzzle` (Priority 1):** Sentence reconstruction and puzzle interactions, routing mouse input to UI or interactive puzzle elements and enabling the cursor.

The Player Controller should not contain puzzle-specific logic.

---

## 7. Player Character

### Class

```text
AWWNS_PlayerCharacter
```

### Responsibilities

- Player movement
- Character representation
- Basic locomotion
- Hosting modular components
- Connecting player actions to gameplay systems

The Player Character should remain lightweight.

Puzzle logic, memory logic, pressure logic, and other systems should be implemented through dedicated components or external systems rather than continuously expanding the Player Character.

### First-Person Camera Representation

The game uses an **arms-only, floating first-person camera**. The camera is not attached to a visible full-body player mesh. This keeps exploration and close-up inspection stable, avoids body/camera clipping, and reduces animation and IK scope.

A simple hidden shadow-proxy mesh may be used when body shadows are needed. It must not affect the first-person camera or interaction collision.

---

## 8. Interactable Objects

### Components, not a base class

Interactive objects are ordinary actors. They gain their role by adding components, so one object can combine roles (an object that is both inspectable and carryable) and props already placed in a level can be made interactive without replacing them.

```text
UWWNSInteractableComponent     generic use: switch, drawer, door (prompt, OnInteracted)
UWWNSInspectableComponent      can be picked up and examined (ClueID, name, description)
UWWNSCarryableComponent        can be carried and placed (ItemID)
UWWNSPlacementTargetComponent  a spot that accepts carried items (AcceptedItemIDs)
```

Normal environment meshes add nothing and are ignored by the interaction trace.

Actors with their own interaction logic in C++ implement the interaction interface (section 10) directly, for example `AMemoryEchoTrigger` and `AWWNSPuzzleSymbol`.

> **Changed from the original design:** an `AWWNS_Interactable` base actor with child classes (`BP_InspectableObject`, `BP_PickupObject`, `BP_Door`, ...) was planned. Components replace it: an inheritance tree cannot express combined roles, and every placed prop would have had to be swapped for a new actor.

---

## 9. Interaction System

### Component

```text
UWWNSInteractionComponent
```

The Interaction Component is attached to the Player Character.

### Responsibilities

- Detect interactable objects
- Perform camera-aligned traces
- Determine what the player is looking at
- Handle interaction input
- Route interaction requests
- Support inspection
- Support pickup/drop interactions

### Trace

A dedicated Unreal collision trace channel should be created:

```text
Interactable
```

The component uses this channel to detect objects that can be interacted with.

The interaction system should avoid unnecessary continuous polling and instead use controlled tracing based on player state and input. It traces only in exploration mode, on a timer (about 15 Hz) rather than every frame, and a second visibility trace confirms line of sight. Inspection (`UWWNSInspectionComponent`) and carrying (`UWWNSCarryComponent`) are separate components on the character, because each is its own player state with its own input context; the interaction component only finds the target and routes the request.

---

## 10. Interaction Interface

### Interface

```text
IWWNSInteractable
```

A C++ interface that Blueprints can also implement, so both C++ actors and Blueprint props can take part.

### Functions

```text
CanInteract(InteractingActor)
OnFocused(InteractingActor)
OnUnfocused(InteractingActor)
Interact(InteractingActor)
GetInteractionPrompt()      e.g. "Inspect", "Pick up"
```

This keeps the interaction system loosely coupled.

Different objects can implement the interface differently without the Player Character needing to know their concrete classes.

> **Changed from the original design:** the planned `BPI_Interactable` was a Blueprint interface, which C++ classes cannot implement. `OnHover` / `OnUnhover` are named `OnFocused` / `OnUnfocused`. There is no `OnInspect`: inspecting is something the player does, so an inspectable object's `Interact` starts inspection, and objects that need to react listen to the Inspectable component's `OnInspected` event.

---

## 11. Inspection System

Inspection is treated as a modular interaction state.

Inspected objects are hidden in the world, and a copy of their meshes is held in front of the camera with first-person rendering. The copy keeps the room's lighting, so the mood of the scene carries into inspection, and first-person rendering prevents world geometry from clipping through it.

> **Changed from the original design:** a separate inspection scene or render-target viewport with its own lighting was planned. It remains an option if some objects prove too dark to read in the room's lighting.

When the player examines an object:

```text
Player looks at object
        ↓
Interaction Component detects object
        ↓
CanInteract()
        ↓
Interact() → Inspection Component begins inspection
        ↓
Inspection state
        ↓
OnInspected (first full inspection)
        ↓
Object-specific response
```

Possible responses include:

- Description
- Dialogue
- Memory Echo
- Camera movement
- Audio
- VFX
- Pressure change
- Story event

---

## 12. Emotional Pressure System

### Subsystem

```text
UWWNSEmotionalPressureSubsystem
```

A game-instance subsystem maintains the current emotional pressure. It is not a component on the player: the environment, audio and UI react to it, and it is not about the player's body. Details: `Docs/Tech/Emotional-Pressure-System.md`.

Conceptual range:

```text
0 ───────────────────────────── 100
Calm                         Critical
```

### Main Functions

```text
AddPressure(float Amount)
ReducePressure(float Amount)
GetCurrentPressure()
```

### Pressure Stages

```text
Low
Medium
High
Maximum
```

The thresholds are project settings. At maximum pressure the collapse starts (section 13).

---

## 13. Pressure Events

The pressure subsystem exposes events rather than forcing other systems to constantly check its value.

Important events include:

```text
OnPressureChanged
OnPressureThresholdReached
OnPressureCritical
```

Other systems can subscribe to these events.

For example:

```text
Pressure increases
        ↓
Threshold reached
        ↓
Environment reacts
        ↓
Lighting changes
Audio distortion increases
VFX appear
UI reacts
```

At critical pressure, the game may trigger a collapse/death state depending on the current level.

---

## 14. Memory Echo System

### Component

```text
UMemoryEchoComponent
```

A Memory Echo Component can be attached to interactable objects or other trigger actors.

Its responsibility is to detect and initiate a memory event.

It should **not** directly own every downstream presentation effect.

### Flow

```text
Memory Echo
     ↓
Memory Triggered
     ↓
Audio / VFX / UI / Pressure / Story
```

This keeps the Memory Echo system reusable.

---

## 15. Memory Data Asset

### Data Asset

```text
DA_MemoryEcho (UPrimaryDataAsset)
```

Example fields:

```text
EchoAudio (TSoftObjectPtr<USoundBase>)
EchoVFX (TSoftObjectPtr<UNiagaraSystem>)
PressureDelta (float)
SubtitleText (FText)
```

### Soft Object References & Memory Optimization

To maintain low memory footprint and prevent hitching across 5 levels, large presentation assets in Data Assets (audio tracks, voiceover lines, Niagara systems) must use **Soft Object References** (`TSoftObjectPtr`) rather than hard pointers (`TObjectPtr` / raw pointers):

- Hard references force Unreal to load all referenced audio files and textures into RAM the moment the Data Asset itself is referenced.
- Soft references keep the Data Asset lightweight. Assets are asynchronously streamed or loaded on-demand via `FStreamableManager` or `AsyncLoad` when the memory is within player proximity or triggered.

The Data Asset allows different memory echoes to be configured without creating unique C++ classes.

---

## 16. Puzzle System

Puzzle logic should be modular and reusable.

Puzzle-specific objects can use:

```text
BPI_PuzzleElement
```

or dedicated Blueprint puzzle actors.

Puzzle success can trigger:

- Story progression
- Memory Echoes
- Flashbacks
- Environmental changes
- New interactions
- Level progression

Puzzle failure can trigger:

- Environmental distortion
- Dialogue fragments
- Memory fragments
- Pressure changes
- Temporary state changes

---

## 17. Puzzle Interface

### Blueprint Interface

```text
BPI_PuzzleElement
```

### Functions

```text
OnPuzzleAction()
OnPuzzleFailed()
OnPuzzleSolved()
```

This allows different puzzle objects to communicate with puzzle controllers without strong dependencies.

---

## 18. Sentence Reconstruction System

One of the game's puzzle mechanics is sentence reconstruction.

The player receives predefined word fragments and must arrange them into the correct sentence.

Example:

```text
I / didn't / mean / to / hurt / you
```

The system checks the player's sequence against the correct sequence.

### Retry and Hint Policy

A failed attempt is registered only when the player submits a complete sentence. Moving fragments never adds Emotional Pressure.

- On each failed submission, reset the sentence, play a short distorted memory or voice response, and add **5 Pressure**.
- Cap the total penalty for one sentence puzzle at **15 Pressure**.
- Initially reject the whole sentence rather than marking every incorrect fragment; the puzzle should reward interpretation of the evidence, not brute force.
- After three failed submissions, replay or emphasize a relevant Memory Echo/environmental clue and subtly pulse one key fragment or clue. The hint guides attention without revealing the complete solution.

### Possible Flow

```text
Player selects fragments
        ↓
Fragments are arranged
        ↓
Puzzle checks sequence
        ↓
Correct?
   ┌────┴────┐
   │         │
  Yes        No
   │         │
Solved     Failed
   │         │
   ▼         ▼
Story      Memory /
Event      Distortion
```

---

## 19. Sentence Puzzle Data Asset

### Data Asset

```text
DA_SentencePuzzle (UPrimaryDataAsset)
```

Example fields:

```text
AvailableFragments (TArray<FText>)
CorrectSequence (TArray<int32>)
OnSolvedEcho (TSoftObjectPtr<UDA_MemoryEcho>)
```

Using a soft reference for `OnSolvedEcho` ensures that memory data assets and their downstream audio/VFX are only loaded when the puzzle is completed.

The same puzzle system can therefore support different sentence puzzles across the five levels.

---

## 20. Story Event System

The game uses story events to connect gameplay actions to narrative progression.

### Data Asset

```text
DA_StoryEvent
```

Example fields:

```text
StoryID
RequiredConditions
TriggeredEvents
UnlockedContent
```

Possible conditions include:

- Puzzle completed
- Memory discovered
- Object inspected
- Story flag active
- Level completed
- Required perspective unlocked

Possible triggered events include:

- Unlocking a memory
- Changing the environment
- Starting dialogue
- Activating a cinematic
- Unlocking a door
- Updating story progression

---

## 21. Save System

### Save Data Container

```text
UWWNS_SaveGame (USaveGame)
```

Serialized fields stored in the `.sav` file:

```text
CurrentLevelName (FName)
StoryFlags (TArray<FName>)
DiscoveredMemoryIDs (TArray<FName>)
CompletedPuzzleIDs (TArray<FName>)
PlayerStats / Decisions (TMap<FName, FString>)
Timestamp (FDateTime)
```

### Subsystem Coordination Flow

Save/load operations are coordinated cleanly by `USaveCoordinationSubsystem` without coupling individual gameplay actors directly to disk I/O:

```text
Save Request (Checkpoint / Level Transition)
                   │
                   ▼
       USaveCoordinationSubsystem
       ┌───────────┴───────────┐
       ▼                       ▼
UStoryProgressionSubsystem   UMemoryTrackingSubsystem
(Story flags & current level) (Discovered echoes & puzzles)
       └───────────┬───────────┘
                   ▼
          Populate UWWNS_SaveGame
                   │
                   ▼
   UGameplayStatics::AsyncSaveGameToSlot (Non-blocking disk write)
```

**Loading Flow:**
1. `USaveCoordinationSubsystem` calls `UGameplayStatics::AsyncLoadGameFromSlot`.
2. On completion delegate, it unpacks `UWWNS_SaveGame`.
3. It pushes story flags and level status into `UStoryProgressionSubsystem`.
4. It pushes discovered memories and puzzle flags into `UMemoryTrackingSubsystem`.
5. Systems notify gameplay via delegate if current level needs updating.

---

## 22. Level Architecture

The game contains five main levels:

```text
L_01_ConfusionDenial
L_02_ReconstructingPast
L_03_FathersWeight
L_04_TheConversation
L_05_TruthAndAcceptance
```

Each level should primarily contain:

- Level-specific environment
- Level-specific puzzle actors
- Level-specific triggers
- Level-specific story events
- Level-specific lighting
- Level-specific audio
- Level-specific cinematics

Reusable systems should remain outside individual level logic.

### Multi-Developer Level Editing (One File Per Actor - OFPA)

Because a 3-person team will be placing assets, lighting, audio triggers, and puzzle elements concurrently, master levels must have **One File Per Actor (OFPA)** enabled (standard in UE5 World Partition):

- **Prevents Binary `.umap` Lockouts:** In traditional levels, any change marks the entire monolithic `.umap` file as dirty, preventing other team members from modifying the map without creating unresolvable binary Git conflicts.
- **Granular Git Tracking:** With OFPA, each actor placed or modified in the level is serialized into its own separate external file (`__ExternalActors__` / `__ExternalObjects__`). Team members can simultaneously dress environments, set up lighting, and tune puzzle triggers in the same level without collision.

---

## 23. Level Transitions

Normal level progression should use the simplest Unreal loading approach that satisfies the project requirements.

Example:

```text
Level 1 Complete
      ↓
Save Progress
      ↓
Update GameInstance
      ↓
Load Level 2
      ↓
Initialize Level 2 GameMode
```

Within-level environmental changes should not automatically require separate streamed levels.

Level 4 remains in the protagonist's player pawn. Its emotional and narrative perspective changes are expressed through dialogue, camera work, environmental transformations, and Sequencer events rather than possessing separate husband, wife, and child pawn classes. This preserves the shared interaction state and avoids unnecessary possession transitions.

---

## 24. Presentation Systems

Presentation systems respond to gameplay events.

These include:

- Audio
- VFX
- Lighting
- Post Processing
- UI
- Cinematics
- Camera effects

Gameplay systems own the state.

Presentation systems own how that state is shown to the player.

Example:

```text
Pressure reaches Critical
        ↓
Gameplay event
        ↓
Presentation systems respond
        ├── Audio distortion
        ├── Post-process effect
        ├── Lighting change
        ├── VFX
        └── UI feedback
```

---

## 25. Audio Organization

```text
Content/Audio/
├── Ambient/
├── Dialogue/
├── SFX/
└── Music/
```

### Ambient

Environmental sounds such as:

- Hospital ambience
- Room tone
- Wind
- Electrical hum
- Distant environmental sounds

### Dialogue

- Character dialogue
- Memory dialogue
- Voice fragments
- Story narration

### SFX

- Doors
- Objects
- Footsteps
- Interaction sounds
- Puzzle feedback

### Music

- Level themes
- Emotional themes
- Tension
- Ending music

---

## 26. Cinematics

Cinematics are organized separately from gameplay logic.

```text
Content/Cinematics/
├── Sequences/
├── Cameras/
└── Animations/
```

Gameplay systems should trigger cinematics rather than embedding cinematic logic directly inside unrelated gameplay classes.

---

## 27. Project Folder Structure

```text
Graduation_Project/
├── Config/
│
├── Content/
│   ├── Art/
│   │   ├── Environment/
│   │   ├── Meshes/
│   │   ├── Materials/
│   │   ├── Textures/
│   │   ├── Props/
│   │   ├── Characters/
│   │   └── VFX/
│   │
│   ├── Audio/
│   │   ├── Ambient/
│   │   ├── Dialogue/
│   │   ├── SFX/
│   │   └── Music/
│   │
│   ├── Blueprints/
│   │   ├── Characters/
│   │   ├── Components/
│   │   ├── Interactables/
│   │   ├── Interfaces/
│   │   ├── Puzzles/
│   │   ├── Memory/
│   │   ├── Emotional/
│   │   └── Triggers/
│   │
│   ├── Cinematics/
│   │   ├── Sequences/
│   │   ├── Cameras/
│   │   └── Animations/
│   │
│   ├── Core/
│   │   ├── Game/
│   │   ├── Player/
│   │   ├── Save/
│   │   └── Systems/
│   │
│   ├── Data/
│   │   ├── Memories/
│   │   ├── Puzzles/
│   │   ├── Dialogue/
│   │   ├── EmotionalObjects/
│   │   ├── Story/
│   │   └── Levels/
│   │
│   ├── Developer/
│   │   ├── Debug/
│   │   └── Test/
│   │
│   ├── Levels/
│   │   ├── L_01_ConfusionDenial/
│   │   ├── L_02_ReconstructingPast/
│   │   ├── L_03_FathersWeight/
│   │   ├── L_04_TheConversation/
│   │   └── L_05_TruthAndAcceptance/
│   │
│   ├── UI/
│   │   ├── HUD/
│   │   ├── Menus/
│   │   ├── Dialogue/
│   │   ├── Puzzles/
│   │   └── Subtitles/
│   │
│   └── Animations/
│       ├── Characters/
│       └── Props/
│
├── Source/
│   └── Graduation_Project/
│       ├── Core/
│       ├── Player/
│       ├── Interaction/
│       ├── Memory/
│       ├── Puzzle/
│       ├── Pressure/
│       └── Save/
│
├── Docs/
│
├── Graduation_Project.uproject
└── README.md
```

---

## 28. C++ vs Blueprint Responsibilities

### C++ Responsibilities

Use C++ for:

- Core gameplay framework classes
- GameInstance
- GameMode
- PlayerController
- PlayerCharacter base class
- Reusable Actor Components
- Interaction tracing
- Pressure calculations
- Interfaces
- Reusable puzzle foundations
- Save system foundations
- Complex calculations

### Blueprint Responsibilities

Use Blueprints for:

- Asset assignment
- Level-specific logic
- Individual interactable behavior
- Puzzle setup
- Memory Echo configuration
- Story event configuration
- Audio/VFX triggering
- Cinematic triggering
- UI behavior
- Rapid iteration

### General Rule

If logic is highly reusable and foundational, prefer C++.

If logic is content-specific and likely to change during level design, prefer Blueprint.

---

## 29. Communication Between Systems

Systems should communicate through:

- Interfaces
- Events
- Delegates
- Data Assets
- GameInstance state
- Controlled references

Avoid unnecessary direct dependencies.

Example:

```text
Puzzle Solved
      ↓
Puzzle Event
      ↓
Story System
      ↓
Memory Unlocked
      ↓
Memory Event
      ↓
Audio / VFX / UI / Pressure
```

This is preferable to having the puzzle directly manipulate every presentation system.

---

## 30. Git and Collaboration Considerations

The project is developed by three team members.

The architecture should minimize conflicts through modularization and clear ownership.

### Important Practices

- Use feature branches.
- Use pull requests for major changes.
- Avoid having multiple people edit the same Blueprint simultaneously when possible.
- Enable One File Per Actor (OFPA) across all master levels so level design, triggers, and lighting can be authored simultaneously without .umap binary conflicts.
- Keep systems modular.
- Establish ownership of major systems.
- Integrate changes regularly.
- Communicate before modifying shared core assets.
- Keep reusable logic separate from level-specific content.

### System Ownership

| Team Member | Primary Ownership |
| --- | --- |
| **Rana Dief — Core Gameplay & Interaction** | Player Character and Controller, Enhanced Input, interaction component and interfaces, inspectable/interactable objects, object inspection, and pickup/drop mechanics. |
| **Osma Alashri — Gameplay Systems & Progression** | Puzzle framework and sentence reconstruction, Memory Echoes, story events, progression, Emotional Pressure, checkpoints, and save/load. |
| **Mahmoud Amr — Environment, 3D & Integration** | Character and environment models, materials, lighting, environmental transformations, audio/VFX integration, and level-side integration of gameplay triggers. |

Cross-system communication must use interfaces, event dispatchers, and data assets. The owning developer approves changes to their reusable system before it is altered by another team member.

### Important Clarification

Interfaces do not prevent Git conflicts or memory corruption.

They reduce coupling between systems, which can make collaboration and maintenance easier.

Git conflicts are managed through:

- Branching
- Pull requests
- Clear ownership
- Regular integration
- Modular files
- Team communication

---

## 31. Architectural Principles

### Single Responsibility

Each class or component should have one primary responsibility.

### Modularity

Systems should be divided into reusable components.

### Low Coupling

Systems should avoid unnecessary direct dependencies.

### Reusability

Common behavior should be reusable across levels.

### Data-Driven Design

Data Assets should control configurable content such as:

- Memories
- Puzzles
- Story events
- Dialogue
- Emotional objects

### Event-Based Communication

Systems should communicate through events where appropriate instead of tightly coupling gameplay and presentation.

### Separation of Gameplay and Presentation

Gameplay determines what happens.

Presentation determines how it looks and sounds.

### Lightweight Player Character

The Player Character should host systems rather than becoming the location for all game logic.

---

## 32. Example Complete Gameplay Flow

Example: The player inspects an important emotional object.

```text
Player looks at object
        ↓
UWWNSInteractionComponent
        ↓
Interactable trace
        ↓
IWWNSInteractable::CanInteract()
        ↓
IWWNSInteractable::Interact() → inspection
        ↓
OnInspected
        ↓
UMemoryEchoComponent
        ↓
Memory Echo triggered
        ↓
DA_MemoryEcho loaded
        ↓
Memory event
        ├── Audio
        ├── VFX
        ├── Subtitle
        ├── Pressure Change
        └── Story Event
                ↓
        Story progression updated
                ↓
        AWWNS_GameInstance
```

---

## 33. Architecture Summary

The architecture of **Words We Never Said** is built around a modular hybrid C++/Blueprint approach.

The key structure is:

```text
Persistent State
    ↓
GameInstance
    ↓
Level Rules
    ↓
GameMode
    ↓
Player Controller
    ↓
Player Character
    ↓
Modular Components
    ├── Interaction
    ├── Emotional Pressure
    └── Memory Echo
            ↓
     Gameplay Events
            ↓
     Story / Puzzle Systems
            ↓
      Presentation
   Audio / VFX / UI /
 Lighting / Cinematics
```

This architecture provides:

- Clear separation of responsibilities
- Reusable gameplay systems
- Data-driven content
- Flexible Blueprint iteration
- Stable C++ foundations
- Lower coupling between systems
- Better collaboration for a three-person team
- Easier expansion across the five game levels
