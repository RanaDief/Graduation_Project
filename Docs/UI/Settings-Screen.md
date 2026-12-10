# Settings screen

Opened from **Settings** on the start screen. The same key art and logo. Right of the logo is a column of tabs (**General**, **Graphics**, **Audio**, **Controls**, **Accessibility**), each an icon above its label; the selected one sits in a soft box with `›` `‹` marks either side. A faint line separates the tabs from the rows, which sit straight on the art in the right half of the screen. Every row shows its label on the left and its value on the right. A choice is shown as `< value >` and a slider as `[ ---o--- ]`. Under the rows are a one-line description of the selected setting and two framed buttons, **Restore Defaults <** and **Apply Changes >**. **• Back** sits at the bottom left and the build version under the tabs.

## Pieces

| What | Where | Role |
|---|---|---|
| `UWWNSGameUserSettings` | `Source/.../WWNSGameUserSettings.h` | The settings object (`GameUserSettingsClassName` in `DefaultEngine.ini`). The engine's video and scalability settings, plus the game's own settings, all saved to `Saved/Config/<Platform>/GameUserSettings.ini`. `ApplyCustomSettings` pushes them to cvars, audio and Slate. Blueprints read them with **Get WWNS Game User Settings**. |
| `UWWNSSettingsConfig` | Project Settings → Game → WWNS Settings (`DefaultGame.ini`) | The sound classes the audio sliders drive, the input mapping contexts that can be rebound, and the list of rebindable keys. |
| `UWWNSSettingsMenuWidget` | `Source/.../WWNSSettingsMenuWidget.h` | All the rows, in `BuildSettings`, plus tabs, keyboard and gamepad input, pending changes, apply and restore. |
| `WBP_SettingsMenu` | `Content/UI/Menus/Settings/` | Layout and look. Class Defaults set **Row Class**, **Tab Class** and **Tab Icons**. |
| `WBP_SettingsTab` | `Content/UI/Menus/Settings/` | One tab: icon and label. C++ parent `UWWNSSettingsTabWidget`. |
| `WBP_SettingRow` | `Content/UI/Menus/Settings/` | One row: label, `<`/`>` arrows, a slider in `[ ]`, and the value. C++ parent `UWWNSSettingRowWidget`. |
| Textures | `Content/UI/Menus/Settings/Textures/` | Tab icons, the selected-tab box (`T_SettingsTabHighlight`, with the chevrons drawn in), the tab divider, the row highlight band, button frames, the slider bar and thumb, and the panel backing (used by the leave-with-changes prompt). |
| Sound classes | `Content/Audio/SoundClasses/` | `SC_Music`, `SC_SFX`, `SC_Ambience`, `SC_Voice`, and the `SM_PlayerVolume` mix the sliders adjust. |

`WBP_MainMenu`'s **Settings Menu Class** is `WBP_SettingsMenu`. The main menu hides itself while settings are open and comes back with **Settings** selected.

## Settings

The **Done** column says whether a setting already changes something in the game. "Stored" means it is saved and readable from Blueprints, but nothing uses it yet because the system it belongs to does not exist yet.

| Tab | Setting | Done |
|---|---|---|
| General | Window Mode (Fullscreen / Borderless / Windowed) | Yes |
| | Resolution (disabled in Borderless) | Yes |
| | V-Sync | Yes |
| | Frame Rate Limit (30–240, Unlimited) | Yes |
| | Field of View (70–110°) | Yes: player camera |
| | Brightness | Yes: display gamma |
| | Reticle, Interaction Prompts, Inspection Controls Hint | Yes: HUD |
| Graphics | Graphics Preset (Low–Cinematic; shows Custom after a group is changed) | Yes |
| | Resolution Scale (50–100%) | Yes |
| | Anti-Aliasing (Off / FXAA / TAA / TSR) | Yes |
| | Texture, Shadow, Global Illumination, Reflections, View Distance, Post-Processing, VFX, Foliage, Shading quality | Yes: scalability groups |
| | Ambient Occlusion, Motion Blur, Chromatic Aberration, Depth of Field, Film Grain, Bloom, Lens Flares | Yes: cvars |
| | Ray Tracing (greyed out unless the GPU and project support it) | Yes |
| Audio | Master Volume, Music, Sound Effects, Ambience, Dialogue | Master yes. The others only once sounds use the sound classes (see below). |
| | Mute in Background | Yes |
| Controls | Mouse Sensitivity, Invert Vertical / Horizontal Look | Yes: player look |
| | Key bindings: Move ×4, Jump, Interact, Put Back (Inspecting) | Yes: Enhanced Input user settings, saved to `Saved/SaveGames/EnhancedInputUserSettings.sav` |
| Accessibility | Subtitles | Stored; also sets the engine's subtitle flag |
| | Subtitle Size, Subtitle Background | Stored |
| | Interface Scale (80–150%) | Yes |
| | Colour Blind Mode and Strength | Yes: Slate colour-vision correction |
| | Camera Shake, Distortion Effects, Reduce Flashing | Stored |

Systems added later should read the stored values (for example, scale camera shakes by **Camera Shake Scale** and the emotional-pressure distortion by **Distortion Intensity**; both are on the Accessibility tab). To react when the player presses Apply, bind to `UWWNSGameUserSettings::OnSettingsApplied`.

## Behaviour

- Changes are pending until **Apply Changes** (or F / gamepad X). **Apply Changes** is disabled while nothing has changed.
- **Restore Defaults** (R / gamepad Y) resets the current tab only. The change still has to be applied.
- **Back** (Esc / gamepad B) with pending changes asks whether to apply, discard or keep editing. Discard puts every value back as it was.
- Up/Down move between rows and Left/Right change the value. Q/E or the shoulder buttons switch tabs. The mouse works everywhere: hover selects a row, the arrows and slider change it, and clicking a tab opens it.
- Key rows: select the row and press Enter, or click it, then press the new key. Escape cancels. Keys in the same group must be unique, so taking a key that is already used swaps the two bindings. **Put Back** is in its own group, so it can share E with Interact.

## Adding a setting

1. Add a `UPROPERTY(Config, BlueprintReadOnly)` field to `UWWNSGameUserSettings`, give it a default in `SetCustomToDefaults`, and, if it has an immediate effect, apply it in `ApplyCustomSettings`.
2. Add a row in `UWWNSSettingsMenuWidget::BuildSettings` with `AddToggle`, `AddChoice` or `AddSlider` in the right tab, with a label, a one-line description and the default.

## Adding a rebindable key

1. In the Input Action, set **Player Mappable Key Settings** with a unique **Name**.
2. Make sure its mapping context is in **Rebindable Contexts** (Project Settings → WWNS Settings).
3. Add an entry to **Key Bindings** with the display name, that mapping name and the default key.

**Actions with several keys that use different modifiers** (such as Move, where W/S/A/D each swizzle or negate the axis) need a separate name for each key. In the mapping context, set each mapping's **Setting Behavior** to *Override Settings* and give it its own **Player Mappable Key Settings → Name** (`IMC_Default` uses `MoveForward`, `MoveBack`, `MoveLeft`, `MoveRight`). Then add one **Key Bindings** entry per name. Enhanced Input matches rebound keys by name only. If the keys share one name, every key gets the modifiers of whichever mapping is processed first; for Move, that made every key walk backwards.

## Sound classes

The volume sliders work through `SM_PlayerVolume` and the four sound classes. A sound only follows the Music / Sound Effects / Ambience / Dialogue slider once its **Sound Class** is set to the matching class. Do this when sounds are imported (or set it in their Sound Cue / MetaSound source). Master volume affects everything.

## Editing the look

`WBP_SettingsMenu` shows real tabs and rows in the widget designer, so you can restyle `WBP_SettingRow` and `WBP_SettingsTab` and see the result in place. Keep the bound widget names: `TabList`, `RowList`, `RestoreDefaultsButton`, `ApplyButton`, `BackButton` in the menu; `LabelText`, `ValueText`, `PrevButton`, `NextButton`, `ValueSlider` in a row; `TabButton`, `IconImage`, `LabelText` in a tab. The colours and brushes for the selected row are on the row's Class Defaults (Style).

## Testing

Open `L_MainMenu`, press Play, then choose **Settings**. The editor applies its own scalability (usually Low, 50% screen percentage) to Play-In-Editor, so the Graphics tab shows those values there. A packaged build shows the player's own. `L_MainMenu` is not in **Maps to Cook** yet (only `L_Development` is). Add it before packaging.

## Icon licence

The tab icons (cog, desktop, volume, gamepad, universal access) are from Font Awesome Free 6, licensed under CC BY 4.0 (https://fontawesome.com/license/free). Credit Font Awesome in the game's credits. The menu text uses Noto Serif Display, as on the start screen (see `Start-Screen.md`).
