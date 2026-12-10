# Pause menu

Pauses the game during play and offers **Resume**, **Settings** and **Quit** (GDD §11.1: "Pause menu with resume, settings, and quit"). It is laid out like the start screen: the frozen game, blurred and darkened, with the same serif buttons in a column on the left under a small **PAUSED** heading.

## Pieces

| What | Where | Role |
|---|---|---|
| `IA_Pause` | `Content/Core/Player/Input/` | The pause input action. |
| `IMC_System` | `Content/Core/Player/Input/` | Maps **Escape**, **P** and gamepad **Start** to `IA_Pause`. Always active, above the exploration, inspection and puzzle contexts. |
| `BP_PlayerController` | `Content/Core/Player/` | Class Defaults → Input: **System Mapping Context**, **Pause Action**. Class Defaults → Pause: **Pause Menu Class**. |
| `AWWNS_PlayerController` | `Source/.../WWNS_PlayerController.h` | Opens and closes the menu: `OpenPauseMenu`, `ClosePauseMenu`, `TogglePauseMenu`, `IsPauseMenuOpen`, `CanOpenPauseMenu`, event `OnPauseMenuChanged`. |
| `WBP_PauseMenu` | `Content/UI/Menus/Pause/` | Layout and look. C++ parent: `UWWNSPauseMenuWidget` (button logic). |
| `T_PauseScrim` | `Content/UI/Menus/Pause/Textures/` | Left-to-right fade that darkens the side the buttons sit on. |
| `T_PauseRule` | `Content/UI/Menus/Pause/Textures/` | The thin line under the heading. |

Everything else is shared with the other menus: `Font_NotoSerifDisplay`, `T_MenuButtonHighlight` (start screen), and `T_SettingsPanel`, `T_SettingsButtonFrame`, `T_SettingsButtonFrameHover` (settings screen) for the leave prompt.

## Behaviour

- **Escape**, **P** or gamepad **Start** opens the menu and pauses the game. The same keys, or gamepad **B**, close it again. Closing happens when the key is released, so holding the key down does not open and close the menu in a loop.
- **Resume** closes the menu. The control mode the player was in (exploration, inspection, puzzle) is applied again, so the mouse looks around or shows the cursor exactly as before. If a screen such as the memory screen was open under the menu, keyboard focus goes back to the button that had it.
- **Settings** opens the settings screen (**Settings Menu Class**, see `Settings-Screen.md`) over the paused game. **Back** returns to the pause menu.
- **Quit** asks **Leave the game?** with **Main Menu**, **Quit Game** and **Cancel**. Cancel is selected first, and the menu column is hidden while the question is up so the two never overlap at large interface scales. **Main Menu** opens **Main Menu Level** (`L_MainMenu`).
- **Nothing is saved when leaving.** The game saves at level completion only, and that save is also the checkpoint a pressure collapse returns to, so the pause menu does not write one. The prompt says so: "Unsaved progress will be lost."
- While the menu is open, game time stands still: timers, subtitles, the symbol flicker and a door that is sliding open all wait and carry on after Resume. The HUD (reticle, prompts) is hidden.
- The menu fades in over **Fade In Time** (0.2 s). One button is selected at a time, by mouse hover or by the arrow keys or the gamepad, the same way as on the start screen. Clicking the background does not lose the selection.

The menu does not open:

- while a pressure collapse is fading out (`UWWNSEmotionalPressureSubsystem::IsCollapsing`);
- while a save or load is running (`USaveCoordinationSubsystem::IsBusy`);
- while something else has already paused the game;
- on the start screen, which uses `BP_MenuPlayerController`.

## Layers

| Layer | Z order |
|---|---|
| Subtitles | 500 |
| Pause menu | 1000 |
| Settings opened from the pause menu | 1001 |
| Performance overlay (F3) | 10000 |
| Pressure collapse curtain | 20000 |

The pause menu covers the memory screen and subtitles. The performance overlay stays on top and F3 still toggles it while paused.

## Editing the look

Restyle `WBP_PauseMenu` in the UMG designer. Keep these widget names, because the C++ class binds to them and the Blueprint will not compile without them:

- buttons `ResumeButton`, `SettingsButton`, `QuitButton`
- the prompt `LeavePrompt` and its buttons `LeaveMainMenuButton`, `LeaveQuitButton`, `LeaveCancelButton`
- `MenuColumn`, the box holding the heading and the three buttons (optional: without it the column stays visible behind the prompt)

Each button's text must be a `TextBlock` placed directly in the button, so the selected colour can be applied. The selected button uses its **Hovered** brush and **Selected Label Color**; the rest use **Label Color** (Class Defaults → Pause Menu|Style).

The backdrop is three layers under the buttons: `Backdrop` (blur), `Tint` (flat dark plum; it also stops clicks reaching widgets under the menu) and `Scrim` (the left-side fade). Lower the tint's alpha to show more of the game.

## Testing

Play any gameplay map and press **P**. In the editor, Escape ends the play session before the game sees it, so Escape only opens the menu in a standalone or packaged game. Inside the open menu Escape works in the editor too.

There are no automation tests for the menu: it needs a local player and real key and mouse events. It was checked with scripted key, mouse and gamepad events in the editor's play session and with scripted standalone runs.

## Not covered yet

- No sound: the project has no menu sounds yet.
- Pause and P are not in the rebindable keys list. A player who rebinds Interact or a move key to P gets both actions on that key.
- Whether leaving should save first is a team decision; see "Nothing is saved when leaving" above.
