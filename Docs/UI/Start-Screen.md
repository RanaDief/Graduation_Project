# Start screen

The first screen of the packaged game: title, **New Game**, **Continue**, **Options**, **Quit** on a black background (GDD §11.1, minimal UI).

## Pieces

| What | Where | Role |
|---|---|---|
| `L_MainMenu` | `Content/WordsWeNeverSaid/Maps/` | Empty map the game starts on (`GameDefaultMap`). World Settings → Game Mode = `BP_MenuGameMode`. |
| `BP_MenuGameMode` | `Content/Core/Game/` | No pawn; player controller = `BP_MenuPlayerController`. |
| `BP_MenuPlayerController` | `Content/Core/Player/` | Shows **Menu Widget Class** (`WBP_MainMenu`) with the cursor and UI-only input. C++ parent: `AWWNSMenuPlayerController`. |
| `WBP_MainMenu` | `Content/UI/Menus/` | Layout and look. C++ parent: `UWWNSMainMenuWidget` (button logic). |

## Behaviour

- **New Game** opens **New Game Level** (Class Defaults of `WBP_MainMenu`; currently `L_Development` until Level 1 has its own map).
- **Continue** is disabled while `CanContinue` returns false, which it does until a save system exists. Override `CanContinue` and handle `OnContinueRequested` then.
- **Options** calls `OnOptionsRequested`; the options menu will open from there.
- **Quit** exits the game (ends PIE in the editor).
- The menu fades in from black over **Fade In Time** (1.5 s). The first enabled button gets keyboard/gamepad focus; arrow keys skip disabled buttons.

## Editing the look

Restyle `WBP_MainMenu` freely in the UMG designer (fonts, colours, background art, layout). Keep four `Button` widgets named `NewGameButton`, `ContinueButton`, `OptionsButton` and `QuitButton`: the C++ class binds to those names and the Blueprint will not compile without them.

## Testing

Open `L_MainMenu` and press Play. The editor still opens on `L_Development` (`EditorStartupMap`), and playing from any other map skips the menu.
