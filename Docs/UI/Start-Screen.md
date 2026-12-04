# Start screen

The first screen of the packaged game: the key art with the logo, and **New Game**, **Continue**, **Settings**, **Quit** in a column under the logo (GDD §11.1, minimal UI).

## Pieces

| What | Where | Role |
|---|---|---|
| `L_MainMenu` | `Content/WordsWeNeverSaid/Maps/` | Empty map the game starts on (`GameDefaultMap`). World Settings → Game Mode = `BP_MenuGameMode`. |
| `BP_MenuGameMode` | `Content/Core/Game/` | No pawn; player controller = `BP_MenuPlayerController`. |
| `BP_MenuPlayerController` | `Content/Core/Player/` | Shows **Menu Widget Class** (`WBP_MainMenu`) with the cursor and UI-only input. C++ parent: `AWWNSMenuPlayerController`. |
| `WBP_MainMenu` | `Content/UI/Menus/` | Layout and look. C++ parent: `UWWNSMainMenuWidget` (button logic). |
| `Start-Screen` | `Content/Art/Art/` | Background key art (2752×1536, includes the logo). Fills the screen, cropped at the edges on non-16:9 screens. |
| `T_MenuButtonHighlight` | `Content/UI/Menus/Textures/` | Selected-button look: warm band fading in from the left, thin marker line and dot on the right. Drawn as a box brush so the marker keeps its size. |
| `Font_NotoSerifDisplay` | `Content/UI/Fonts/` | Button font (Noto Serif Display Regular, 32 pt, letter spacing 10). |

## Behaviour

- **New Game** opens **New Game Level** (Class Defaults of `WBP_MainMenu`; currently `L_Development` until Level 1 has its own map).
- **Continue** is disabled while `CanContinue` returns false, which it does until a save system exists. Override `CanContinue` and handle `OnContinueRequested` then.
- **Settings** (the `OptionsButton`) opens the settings menu (**Settings Menu Class**, see `Settings-Screen.md`) and then calls `OnOptionsRequested`.
- **Quit** exits the game (ends PIE in the editor).
- The menu fades in from black over **Fade In Time** (1.5 s). The first enabled button gets keyboard/gamepad focus; arrow keys skip disabled buttons.
- One button is selected at a time. Hovering with the mouse selects it, as does moving with the keyboard/gamepad, so there is never a second highlight. The selected button uses its **Hovered** brush and **Selected Label Color**; the rest use **Label Color** (Class Defaults → Main Menu|Style).
- Clicking the background does not lose the selection; arrow keys keep working.

## Editing the look

Restyle `WBP_MainMenu` freely in the UMG designer (fonts, colours, background art, layout). Each button's text must be a `TextBlock` placed directly in the button, so the selected colour can be applied. Keep four `Button` widgets named `NewGameButton`, `ContinueButton`, `OptionsButton` and `QuitButton`: the C++ class binds to those names and the Blueprint will not compile without them.

## Testing

Open `L_MainMenu` and press Play. The editor still opens on `L_Development` (`EditorStartupMap`), and playing from any other map skips the menu.

## Font licence

Noto Serif Display is © 2022 The Noto Project Authors and licensed under the SIL Open Font License 1.1 (https://openfontlicense.org), which allows bundling it in the game. Before a public release, ship the licence text (`OFL.txt` from https://github.com/notofonts/latin-greek-cyrillic) with the build and list the font in the credits.
