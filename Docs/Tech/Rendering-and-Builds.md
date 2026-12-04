# Rendering and Builds

How the game renders, and how to make a packaged build. Target: a commercial PC release (Windows first, Linux too).

## Rendering pipeline

Set in `Config/DefaultEngine.ini` (`[/Script/Engine.RendererSettings]`). All lighting is **dynamic**: lights, memory events and distortion effects change at runtime, so nothing is baked and there is no "Build Lighting" step.

| Feature | Setting | Why |
|---|---|---|
| Global illumination | Lumen (`r.DynamicGlobalIlluminationMethod=1`) | Bounced light from lamps and windows, reacts to runtime changes. |
| Reflections | Lumen (`r.ReflectionMethod=1`) | Matches the GI. |
| Mesh distance fields | On | Required by software Lumen (works on any SM5 GPU). |
| Static lighting | Off (`r.AllowStaticLighting=False`) | No lightmaps; keep every light **Movable**. Stationary/Static lights will look wrong. |
| Shadows | Virtual Shadow Maps | Sharp, stable shadows; pairs with Nanite. |
| Anti-aliasing | TSR (engine default) | Deliberately not set in config, so the player's Settings > Graphics choice wins. |
| Hardware ray tracing | Compiled in, **off by default** | Players with RT GPUs can turn on Settings > Graphics > Ray Tracing (hardware Lumen). |
| Motion blur | Off by default | Comfort; first-person puzzle game. |

### Graphics APIs

| Platform | Primary | Fallback |
|---|---|---|
| Windows | DirectX 12, SM6 | DirectX 11, SM5 (older GPUs) |
| Linux | Vulkan SM6 | Vulkan SM5 |

### Quality presets and first launch

The quality presets (Low → Cinematic) scale Lumen, shadows, reflections and so on through the engine's scalability groups; the Settings menu exposes them.

On the **first launch of a packaged build**, the game benchmarks the CPU/GPU and picks a preset (`UWWNSGameUserSettings::AutoDetectQualityOnFirstRun`). It runs once per machine and never in the editor. After a big rendering change that makes old saved presets wrong, raise `CurrentAutoDetectVersion` in `WWNSGameUserSettings.cpp` so every player is detected again once.

### Rules for content

- Every light is **Movable**.
- Avoid many overlapping shadow-casting lights in one room (GDD §12.4); prefer one key light plus emissive/bounce.
- Use Nanite for dense static meshes; keep translucent and masked materials to what is needed.
- Profile representative scenes early on the team's target hardware, and record results. In Development builds press **F3** for the performance overlay ([Performance-Overlay.md](Performance-Overlay.md)); `stat gpu` and `ProfileGPU` go deeper.

## Making a build

Close the editor first, then from the project folder:

```bash
Scripts/BuildGame.sh                 # Linux, Development
Scripts/BuildGame.sh Shipping        # Linux, release build
Scripts/BuildGame.sh Shipping --clean
```

```bat
Scripts\BuildGame.bat                rem Windows, Development
Scripts\BuildGame.bat Shipping       rem Windows, release build
```

The script builds the code, cooks the content, packages it (pak + IoStore, compressed) and copies it to `Packaged/<Platform>-<Config>/` (git-ignored). The full log goes to `Packaged/Logs/`. It fails, with the errors printed, if the build fails or the cook reports errors, so a "succeeded" build is one worth sharing.

Engine location: `UE_ROOT` environment variable; defaults are `/opt/unreal-engine` (Linux) and `C:\Program Files\Epic Games\UE_5.8` (Windows). Windows builds need to be made on Windows.

| Config | Use |
|---|---|
| **Development** | Team testing and playtests. Has the console (`~`) and logs. |
| **Shipping** | Anything given to players (release, festival, store). No console, no logging, no debug files. |

CI runs this same script on every pull request, and a version tag makes a release build: see [CI-CD.md](CI-CD.md).

The `Packaging` settings in `Config/DefaultGame.ini` match the script, so **Platforms > Package Project** in the editor gives the same result.

### Before a build

- **New map?** Add it to `+MapsToCook` in `Config/DefaultGame.ini`. A map missing there opens in the editor but not in the build.
- **Asset only referenced from config** (Project Settings, not from a level or Blueprint)? Add its folder to `+DirectoriesToAlwaysCook`.
- Bump `ProjectVersion` in `DefaultGame.ini` for a build you hand out; it shows in the menus.

### After a build

Run it from `Packaged/...` (not the editor) and check: main menu loads, Play reaches gameplay, settings apply and persist after restart, and the frame rate on the target hardware (F3, or the `LogWWNSPerf` summary in the game's log). Record the hardware and config in the test notes (GDD §12.4).

### Troubleshooting

| Symptom | Cause and fix |
|---|---|
| `Access to the path '.../Engine/Programs/AutomationTool' is denied` | The engine is installed read-only. The scripts already redirect UAT's logs to `Packaged/Logs/UAT`; if you run `RunUAT` by hand, set `uebp_EngineSavedFolder` and `uebp_LogFolder` to a writable folder. |
| `Cook failed`, exit 25, but the cook log says `Success - 0 error(s)` and the build log shows `Signal 11` | The cook finished but its process crashed while shutting down (a known engine issue on Linux). `BuildGame.sh` detects this and packages the cooked content anyway; if you ran `RunUAT` by hand, rerun it with `-skipbuild -skipcook`. |
| `Unable to find package ... BP_GameInstance` (1 cook warning) | `GameInstanceClass` in `DefaultEngine.ini` points at a game instance that is not created yet (planned in `05-Architecture-Design.md`). Harmless: the engine uses its default one. Goes away when it is added. |
| `Ensure ... AssetBaseClassLoaded ... GameFeatureData` at game start | The template's GameFeatureData scan in `DefaultGame.ini`. The editor needs it (an editor plugin loads GameFeatures) but the game does not have the plugin. Harmless; Shipping does not report it. |
| First launch sits on a black/loading screen for ~30 s | The one-time graphics benchmark and shader warm-up. Later launches load in about a second. |
