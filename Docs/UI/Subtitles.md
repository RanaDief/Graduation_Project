# Subtitles

One subtitle system for the whole game: memory echoes, cutscenes, flashbacks and dialogue all send their lines to it, and one widget shows them with the player's subtitle settings.

## Pieces

| What | Where | Role |
|---|---|---|
| `UWWNSSubtitleSubsystem` | `Source/.../WWNSSubtitleSubsystem.h` | Game-wide service: which line is on screen, for how long, which wins when two overlap. Clears everything on map change. |
| `UWWNSSubtitleWidget` | `Source/.../WWNSSubtitleWidget.h` | C++ parent of the widget: fills the named widgets and applies the player's settings. |
| `WBP_Subtitles` | `Content/UI/Subtitles/` | Layout and look. Restyle freely in the UMG designer. |
| Subtitle Widget Class | Project Settings > Game > WWNS Settings > Subtitles | Which widget the subsystem creates (`WBP_Subtitles`). The folder is always cooked, because only config refers to it. |

## Showing a line

From any Blueprint: **Get Game Instance Subsystem** (`WWNS Subtitle Subsystem`) → **Show Subtitle**.

| Input | Meaning |
|---|---|
| Text | The line. Use `FText` from a String Table so it can be translated. |
| Duration | Seconds on screen. `0` = long enough to read it (3 to 12 s). Negative = stays until **Clear Subtitle**. |
| Speaker *(advanced)* | Name shown above the line; leave empty for none. |
| Priority *(advanced)* | `Low` ambient lines, `Normal` memory echoes and flashbacks, `High` cutscenes and dialogue. |

It returns an **Id**. Keep it if you may need to remove the line early: **Clear Subtitle (Id)**. **Clear All Subtitles** removes everything, for example when a cutscene is skipped.

Rules:
- One line on screen at a time.
- A new line **replaces** the current one if its priority is the same or higher (the replaced line is dropped, not resumed).
- A **lower-priority** line waits and shows, with its full duration, when the current one ends.
- Timers use game time: a line holds while the game is paused.
- Every line is cleared when a new map loads.

**On Subtitle Changed** is broadcast on every change (Id 0 = the screen is clear), for anything else that needs to react.

## Cutscenes (Sequencer)

1. In the Level Sequence, add an **Event Track** (to the Director Blueprint).
2. Add a key where each line starts. In its event, call **Show Subtitle** with the line, its duration (the length of the voice clip, or 0 for reading time) and Speaker, Priority `High`.
3. If the cutscene can be skipped, call **Clear All Subtitles** when it is.

Lines and timing then live in the cutscene, next to the audio they belong to.

## Memory echoes

A memory's `SubtitleText` (Docs/Gameplay/Memory-Echoes.md) goes through this system at priority `Normal`, for the length of its audio or the reading time, whichever is longer, and is cleared when the echo closes.

## Changing the look (`WBP_Subtitles`)

The widget works without Blueprint code as long as it keeps these names:

| Name | Type | Required | Gets |
|---|---|---|---|
| `SubtitleText` | Text Block | yes | The line; font size from Subtitle Size. |
| `SpeakerText` | Text Block | no | The speaker; hidden when empty. |
| `Backing` | Border | no | Its brush colour's opacity follows Subtitle Background. |

- Font, colour, shadow, position, wrapping: change them in the designer; only the font **size** is set from the player's setting.
- The sizes for each setting are **Font Sizes** (Small, Medium, Large, Extra Large) and **Background Opacity** (None, Dim, Solid) in the widget's Class Defaults.
- For fades or other animation, override **Show Subtitle** / **Hide Subtitle** in the Event Graph; call the parent first to keep the text and settings handling.
- Keep the widget non-interactive (it is shown as *Hit Test Invisible*), so it never takes clicks or focus.

## Settings

Settings > Accessibility: **Subtitles** (on/off), **Subtitle Size**, **Subtitle Background** (`UWWNSGameUserSettings`). They apply from the next line shown. Lines are still tracked while subtitles are off, so turning them on mid-cutscene shows the next line.
