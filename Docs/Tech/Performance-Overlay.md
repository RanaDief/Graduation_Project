# Performance Overlay

An in-game panel for performance testing. It is in **Development** builds and in PIE, never in Shipping.
Code: `UWWNSPerfOverlaySubsystem` (game instance subsystem), `SWWNSPerfOverlay` (Slate panel), `FWWNSHardwareMonitor` (GPU driver stats).

## Using it

| Control | Effect |
|---|---|
| **F3** | Cycle off → compact → full. Works in menus, gameplay and while paused. In the editor it only reacts while the PIE viewport has focus. |
| `wwns.PerfOverlay 0\|1\|2` | Same, from the console (`~`). |
| `wwns.PerfOverlay.Corner 0-3` | Top left, top right, bottom left, bottom right. |
| `wwns.PerfOverlay.Scale 1.5` | Larger text (0.5 to 3). |
| `-PerfOverlay` | Launch argument: start with the full panel. |

Example for a playtest build:

```bash
Packaged/Linux-Development/WordsWeNeverSaid.sh -PerfOverlay
Packaged/Linux-Development/WordsWeNeverSaid.sh -ExecCmds="wwns.PerfOverlay 1, wwns.PerfOverlay.Corner 1"
```

## What it shows

**Compact:** FPS, frame time, GPU %, CPU %, and what limits the frame rate.

**Full:**

| Line | Meaning |
|---|---|
| FPS | Current, average and 1% low over the last ~1000 frames; hitches (frames over 50 ms) since the map loaded. Green ≥ 59, yellow ≥ 29, red below. |
| Frame | Frame time and its parts, as in `stat unit`: game thread, render thread, RHI thread, GPU. The one limiting the frame is yellow. |
| Limit | GPU bound, game/render/RHI thread bound, or capped (V-Sync or the frame-rate limit is holding it back). |
| CPU / RAM | The game's CPU use as a share of all threads; game and system RAM. |
| GPU | Whole-GPU utilization, VRAM, temperature, clock and power, read from the driver (see below). |
| Draws | Draw calls and primitives last frame. |
| Render | Resolution and screen percentage, anti-aliasing, GI (Lumen SW/HW RT), quality preset, V-Sync, frame cap: the settings actually in effect. |
| Hardware | GPU, graphics API and shader platform, CPU. |
| Location | Map, player position and time on the map. Put this in bug reports about slow spots. |
| Graph | The last 240 frames: frame time (white) and GPU time (orange), with 60 and 30 FPS guides. |

### GPU driver stats

The engine only reports GPU *time* on PC, so utilization, VRAM, temperature, clock and power come from the driver:

- **NVIDIA** (Windows and Linux): NVML, loaded from the installed driver. Nothing extra is shipped.
- **AMD on Linux**: the `amdgpu` sysfs files.
- **Anything else** (AMD/Intel on Windows, Intel on Linux): the GPU line shows "~N% of frame" (GPU time ÷ frame time) and "(no driver stats)".

Which source is used is logged at startup: `LogWWNSPerf: Hardware monitor: GPU ..., source NVML`.

## Log summary

Each map gets a one-line summary in the log (`Saved/Logs/WordsWeNeverSaid.log`) when the map changes, the window is closed, or the game quits:

```
LogWWNSPerf: Perf summary (window closed) L_MainMenu: 0:19 played, avg 79.5 FPS (12.58 ms), worst frame 54 ms, 2 hitches (>50 ms), peak VRAM 2.4 GB, peak GPU 57 C, peak game RAM 1.8 GB
```

The summary is written whether or not the panel is visible, so the log of any Development playtest has it. The first frames after a load are not counted.

## Recording a test

For each test, write down: build config and version, the Render and Hardware lines, the map and position, and the FPS line (or the log summary). Profile with the frame cap off (Settings > Graphics) or the result reads "capped". For deeper digging use `stat gpu`, `ProfileGPU` or Unreal Insights.
