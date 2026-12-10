# Level 1 memory sources (Blender)

Scripts that make the bracelet model, the door-symbol glow shapes and the clock
and bracelet memory videos. Blender 5.2, EEVEE, no add-ons. Run from this folder.

| Output | How |
| --- | --- |
| `../Source/SM_HospitalBracelet.fbx` | `blender -b --factory-startup -P export_bracelet.py` |
| `../Source/SM_DoorSymbolGlow_*.fbx` | `blender -b --factory-startup -P export_symbols.py` |
| `Content/Movies/M_Memory_Clock.webm` | render `clock_road.py`, `clock_shards.py` (needs road frame 100), `clock_face.py`; `python3 clock_audio.py`; assemble (below) |
| `Content/Movies/M_Memory_Bracelet.webm` | render `bracelet_floor.py`, `bracelet_bed.py`; `python3 bracelet_audio.py`; assemble (below) |

Frames and audio go to `$MEMORY_RENDER_OUT` (default `/tmp/wwns_memory_renders`).
The label texture `../Source/T_HospitalBracelet_Label.png` was drawn with
ImageMagick; the name on it is deliberately worn and unreadable, since the
protagonist's name is not decided yet. Replace the texture to show a real name.

Assemble (1344x768, 24 fps, VP9 + Opus, like the photo memory):

```sh
cd "$MEMORY_RENDER_OUT"
ffmpeg -framerate 24 -i clock_road/f_%04d.png -framerate 24 -i clock_shards/f_%04d.png \
  -framerate 24 -i clock_face/f_%04d.png -i clock.wav -filter_complex \
  "[0]fade=out:st=4.2:d=0.3:color=white,format=yuv420p[a];[1]fade=in:st=0:d=0.3:color=white,fade=out:st=2.4:d=0.35,format=yuv420p[b];[2]fade=in:st=0:d=0.5,fade=out:st=3.2:d=0.55,format=yuv420p[c];[a][b][c]concat=n=3:v=1:a=0,vignette=PI/5,noise=alls=5:allf=t,format=yuv420p[v]" \
  -map "[v]" -map 3:a -c:v libvpx-vp9 -b:v 4M -row-mt 1 -c:a libopus -b:a 128k -shortest M_Memory_Clock.webm

ffmpeg -framerate 24 -i bracelet_floor/f_%04d.png -framerate 24 -i bracelet_bed/f_%04d.png -i bracelet.wav -filter_complex \
  "[0]fade=in:st=0:d=0.6,fade=out:st=4.6:d=0.4,format=yuv420p[a];[1]fade=in:st=0:d=0.5,fade=out:st=4.9:d=0.6,format=yuv420p[b];[a][b]concat=n=2:v=1:a=0,vignette=PI/5,noise=alls=5:allf=t,format=yuv420p[v]" \
  -map "[v]" -map 2:a -c:v libvpx-vp9 -b:v 4M -row-mt 1 -c:a libopus -b:a 128k -shortest M_Memory_Bracelet.webm
```

These are stand-ins made without an AI video generator; the photo memory
(`M_Memory_FatherSon.webm`) came from Canva. To swap a video, replace the
`.webm` in `Content/Movies` and keep its name.
