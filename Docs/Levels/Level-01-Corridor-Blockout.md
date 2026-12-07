# Level 1 corridor blockout

Blockout of everything in Level 1 that was not modelled yet: the corridor behind the hospital door, its props, the living-room door at the end, and three stand-ins that belong inside the room. Design: `Level-01-Hospital.md`, "Level Ending".

It lives in its own map, `Content/WordsWeNeverSaid/Maps/Development/L_Level1_Corridor`, so it does not touch `L_Development`. Everything is placed at the hospital room's world coordinates, so it lines up with the room's door when both are loaded together.

## What is in the map

| Folder | Contents |
|---|---|
| `Corridor/Shell` | Floor, ceiling, both side walls, the wall around the room's doorway and the far end wall. 320 cm wide, 320 cm high, 38.4 m long, running toward -X from the room door. |
| `Corridor/Trim` | Skirting, handrails and brackets on both sides, broken at the side doors. |
| `Corridor/SideDoors` | Five closed doors that match the room's door: the same door, frame and handle meshes and the same materials (`MI_FIX_DOOR_TwoSided_BlenderMatch` on the leaf), with the handle on the corridor face placed as on the room door's corridor side. The door texture has the circle, triangle and square baked in, so every side door shows them too. They do not open. |
| `Corridor/Lights` | Six ceiling fixtures, five with a rect light (two of them dim), and a bounded post-process volume that stops auto exposure from brightening the corridor. |
| `Corridor/LivingRoomDoor` | The "familiar-looking door" at the far end, with warm light under it, and `L1_LivingRoomEntrance` (`BP_L1_LivingRoomEntrance`), the invisible level exit in front of it: see `Docs/Gameplay/Level-Exit.md`. |
| `Corridor/Props` | Wheelchair, waiting bench, medical trolley, notice board, hanging sign. Three props are real models. The gurney is `SM_Hospital_Gurney` in `Content/Art/Props/Hospital/Gurney`: reduced from the hospital bed model to 7,306 triangles with two lower LODs (3,652 and 1,462), a 1024 colour texture painted to its UV layout and the bed's normal map, against the left handrail with the centre lane clear. The fire extinguisher is `SM_Hospital_FireExtinguisher` in `Content/Art/Props/Hospital/FireExtinguisher`: 50 cm tall, 2,550 triangles with two lower LODs, a 512 colour texture and 256 ORM and normal textures, generated with Tripo. The medicine trolley is `SM_Hospital_MedicineTrolley` in `Content/Art/Props/Hospital/MedicineTrolley`: a two-shelf white trolley, 90 cm tall with a 54 by 79 cm footprint, 5,320 triangles with two lower LODs (2,659 and 1,064), a 1024 colour texture and no normal map, one box for collision, against the right wall at X -3350 where its stand-in was. |
| `RoomAdditions` | Heart monitor beside the bed, a blanket-and-head shape for the father in the bed, a mobile phone on the bedside cabinet. These sit at room coordinates and only make sense once the room is loaded with this map. |
| `Temp` | A preview PlayerStart and an invisible blocker in the doorway, so the map can be played on its own. Delete both when the corridor is attached to the room. |

Every blockout group has a yellow text label that is hidden in game.

## Materials

`Content/Art/Materials/Hospital`:

- `M_Hospital_WorldAligned`: tiles a texture by world position, so a panel can be stretched to any length without stretching the texture. It expects axis-aligned boxes. Instance parameters: **Texture Size** (cm per repeat), **World Offset**, **Tint**, **Roughness**, **Normal Strength**, and switches for the roughness and ambient occlusion maps.
- `MI_Hospital_Corridor_Wall` and `MI_Hospital_Corridor_Floor` use the room's own wall plaster and floor wood textures (`T_Hospital_Wall_Plaster_BlendBlender_v2`, `T_Hospital_Floor_Wood_MATCHED`). The floor's Texture Size of 376 gives planks the same width as the room's. They run along the corridor; the room's run across it.
- `MI_Hospital_Corridor_Ceiling` uses the new ceiling tile textures. Texture Size 384 makes each tile 64 cm, and World Offset lines the tile grid up with the walls.
- `M_Blockout` and its `MI_Blockout_*` instances are flat colours for the stand-in props.

`Content/Art/Textures/Hospital/T_Hospital_CeilingTile_*` are "Office Ceiling 001" from ambientCG (https://ambientcg.com/a/OfficeCeiling001), licensed CC0.

## Attaching it to the room

Not done yet, on purpose: `L_Development` is a single binary file, so only one person can change it at a time.

1. Open `L_Development`, then **Window > Levels > Levels > Add Existing** and pick `L_Level1_Corridor`. Set it to **Always Loaded**.
2. Delete the two actors in the corridor map's `Temp` folder.
3. Two invisible blockers in `L_Development` reach into the corridor and have to be shortened or split. `RoomBlocker_Wall_Door` spans the whole door wall (X -662 to -562), so it blocks the doorway and the first 90 cm of the corridor. `RoomBlocker_Wall_Cabinet` (Y 396 to 496, out to X -700) takes about 60 cm off one side of the corridor for its first 1.3 m.
4. The room's door needs the symbol puzzle (`BP_L1_SymbolPuzzleController`) so it can open.
5. Select `L1_LivingRoomEntrance` and reset **Required Flags** to the Blueprint's default (`L1_CorridorUnlocked`). It is emptied in this map so the ending can be played without the room.

## Tested

Played on its own on 2026-12-06 (editor build run as a game, real move input injected, not attached to the room).

| Check | Result |
|---|---|
| Spawn | The player stands on the floor and does not fall. |
| Floor and ceiling | Solid at all 285 points checked, every 40 cm along three lanes. |
| Walk the centre lane, room end to living-room door | 36.7 m in 14.8 s with nothing in the way, and back again. |
| Side walls, side doors, living-room door, doorway blocker | All stop the player. |
| Lanes between Y 250 and Y 345 | Reach the far end. The gurney nudges a player on its side toward the centre. |
| Lanes close to the walls | Blocked by props, as placed: the gurney on the left (X -1371), the wheelchair on the right (X -1994). |
| Climbing props | Was possible: the bench seats are 45 cm high, exactly the character's step height. Every component in `Corridor/Props` now has **Can Character Step Up On** set to No. At the wheelchair the player still rises 11 cm against its footrest before stopping. |

Not tested: the corridor attached to the room and performance in a packaged build. The level ending was tested on 2026-12-07: see `Docs/Gameplay/Level-Exit.md`.

## Not covered yet

- The hospital fading away as the player nears the living-room door. The fade to black and the level-complete step are in place (`Docs/Gameplay/Level-Exit.md`).
- Real models. Every `BLOCKOUT:` label marks a stand-in to replace.
- Light flicker and the pressure effects.
- Final lighting. With the room's cream walls the corridor reads dim, not dark. The rect lights in `Corridor/Lights` and the exposure volume's minimum are the values to lower.
