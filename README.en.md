# HUDPlayerFace

[Português](README.md) | **English**

A 3D portrait of your own character on the HUD for **aCis 409** (Lineage II Interlude).

`PlayerFace.dll` draws your character, live and in 3D, inside a diamond on the screen, in the style of the Garden interface status window: diamond background and frame, with a level plate below. Everything the character wears shows (armor, weapon, hat, accessories, hair), framed on the face.

It is client only:

| Part | What it does |
|---|---|
| **Client** (`client/PlayerFace.dll`) | Draws the portrait and the level, and handles clicking and dragging. |

No change to the server, to `interface.u` or to any `.dat` or `.utx`: the images are inside the DLL.

---

## Features

- **Fixed posture:** the portrait learns the normal standing animation (`wait`) when the character stands still for 1 second, and keeps showing that posture while the character runs, fights, sits or gets hit. The combat stance (`AtkWait`) is left out, the head does not turn toward the target, and the damage flinch does not show in the portrait. In the world, the character keeps doing all of that as usual.
- **Fixed light:** the face does not change color with the lights of the place where the character stands. The light color, brightness and direction can be set.
- **Level** below the diamond, with the Garden interface digits.
- **Click** on the diamond to target yourself, like a click on the status window. The click does not reach the terrain: the character does not walk.
- **Drag** with the left button to move the diamond; the position is saved in `PlayerFace.ini`.
- **Live settings:** `PlayerFace.ini` is read again every second, so the camera, light and position can be tuned with the game open.

---

## How it works

- `UInteractionMaster::MasterProcessPostRender` draws the game interface after the world. The DLL draws the portrait right before it: over the world, under the windows.
- The character is drawn by a second scene node (`FActorSceneNode`) with its own camera, in a viewport the size of the diamond. The diamond is clipped with the depth buffer: outside it the depth is 0, and the world stays visible there.
- Only while the portrait is drawn:
  - the animation channel is swapped for the learned standing pose, and the channels blended on top are left out;
  - the bone controllers (`SetBoneDirection`, which turns the head to the target, and `SetBoneRotation`/`SetBoneLocation`) are left out;
  - the damage flag read by `APawn::SpineRotation` is cleared.
  Right after, everything is put back and the world pose is computed again.
- With CPU skinning (this client's default), the DLL asks the vertex pool to skin the portrait again; otherwise it would repeat the vertices of the world animation.
- The portrait light is a directional light made by the DLL (as the editor's mesh viewer does), and the ambient light goes through the render interface's `SetAmbientLight`.
- The level comes from `UNetworkHandler::GetUser`. The click calls the same `nwindow.dll` function that the interface's `RequestSelfTarget` uses.
- The mouse is read from the game window (subclass) and from `UWindowsViewport::CauseInputEvent`, where DirectInput goes through. A click on the diamond is swallowed until the button is released.
- `l2.exe` loads the DLL through its import table. Apart from that import entry in `l2.exe`, no game file is changed.

---

## Requirements

- aCis 409 Interlude client, with the usual `Engine.dll` / `Core.dll`.
- Windows 10/11 (the DLL uses the Universal C Runtime, also present on an updated Windows 7/8).

---

## Installation

1. Copy `client/PlayerFace.dll` and `client/PlayerFace.ini` to the client's `system` folder.
2. Add the DLL to the import table of `l2.exe`, so the game loads it at start (needs Python 3 and `pip install pefile`):

   ```
   py -3 dll\tools\add_import.py "C:\path\to\client\system\l2.exe"
   ```

   - The script keeps a copy as `l2.exe.bak`.
   - It changes nothing if the import is already there.
   - It also works on an `l2.exe` that already imports `ArmorGlow.dll` and `RankIcons.dll`.
   - On the original `l2.exe`, whose last section (`.rsrc`) is read only, the script adds a new section (`.rimp`) for the import table.
   - Ship the changed `l2.exe` to your players together with the DLL: without it, the game does not start.

Any DLL loader your client already has can load `PlayerFace.dll` too. No function needs to be called; the DLL only has to be loaded.

---

## Configuration

### `system/PlayerFace.ini`

The game reads the file again every second. Colors are `0xAARRGGBB`. The comments in the file are in Portuguese.

**Position and camera**

| Key | Meaning |
|---|---|
| `Enabled` | `0` turns the portrait off on this client. |
| `PosX`, `PosY` | Position on screen, in pixels. Negative counts from the right / bottom edge. Dragging the diamond writes here. |
| `Size` | Size of the portrait, in pixels. |
| `FOV` | Field of view in degrees: smaller = closer. |
| `Distance` | Distance of the camera in front of the face. |
| `CamZ`, `Pitch` | Camera height relative to the face and tilt in degrees (`Pitch` > 0 looks up). A lower camera looking up shows the face under hat brims. Set both together: `Pitch` ≈ arctan(−`CamZ` ÷ `Distance`). Default `CamZ=-6`, `Pitch=11`. |
| `SideOffset`, `YawOffset` | Camera moved to the side (> 0 = the character's left) and turned around the face, for a 3/4 view. |
| `HeadBone`, `FaceZ` | `1` = aims at the head bone; `FaceZ` moves the aimed point up. |
| `HeadBoneName`, `HeadZ` | Bone used when the character's own is not found; without a bone, the height of the face above the character's center. |
| `AspectFix` | `1` = projection with the portrait's own aspect (`0` = the screen's, stretched). |
| `ClearZ` | `1` = clears the depth inside the portrait before drawing (always done for the diamond). |

**Posture**

| Key | Meaning |
|---|---|
| `Pose` | `1` = shows the standing pose instead of the live animation. |
| `PoseMatch`, `PoseExclude` | The pose is learned in an animation whose name contains a word of `PoseMatch` and none of `PoseExclude` (comma separated lists). Default `wait` and `sit,atk`. |
| `HeadForward` | `1` = the head always looks ahead (it does not turn to the target). |
| `FixedPosture` | `1` = no damage flinch and no foot or script bone adjustments. |

**Light**

| Key | Meaning |
|---|---|
| `PortraitLight` | `1` = fixed portrait light, `0` = the lights of the place where the character stands. |
| `Ambient`, `LightColor` | Color of the ambient light and of the directional light. |
| `LightBrightness` | Brightness of the directional light. |
| `LightYaw`, `LightPitch` | Light direction in degrees: around the face, from the camera, and from above. |

**Look**

| Key | Meaning |
|---|---|
| `Shape` | `0` = square, `1` = diamond. |
| `SkinImage`, `LevelImage`, `DigitsImage` | Images of the background/frame, the level plate and the digits 0-9. Empty = image built into the DLL; a PNG/BMP file in the `system` folder replaces it; `none` = no image (drawn by the DLL). |
| `SkinX`, `SkinY`, `SkinRadius`, `SkinBorder` | Diamond of `SkinImage`: center, half diagonal and border width, in image pixels. The image is scaled so that the diamond fills the portrait. |
| `LevelImageX`, `LevelImageY` | Top-left corner of `LevelImage`, in `SkinImage` pixels. |
| `DigitWidth`, `DigitHeight`, `DigitAdvance` | Size of one digit in `DigitsImage` and distance between two digits. |
| `DigitsX`, `DigitsY` | Center and top of the digits, in `SkinImage` pixels. |
| `DigitScale` | Size of the digits, keeping their center in place (`1` = the scale of `SkinImage`). Default `0.85`. |
| `ShowLevel` | `1` = shows the level. |
| `Background`, `FrameWidth`, `FrameColor`, `FrameShade`, `FrameOutline` | Drawn background and frame, used when `SkinImage` is `none`. |
| `LevelFormat`, `LevelFont`, `LevelFontSize`, `LevelColor`, `LevelOffsetY` | Level text drawn with a Windows font, used when `SkinImage` is `none`. |

**Other**

| Key | Meaning |
|---|---|
| `Draggable` | `1` = the portrait can be dragged with the left button. A simple click always targets your own character. |
| `Log` | `1` = writes `system/PlayerFace.log`. |

---

## Changing the images

The built-in images are in `dll/skin/`:

| File | Content |
|---|---|
| `SW_PawnBG.png` | Background and frame of the diamond (87x92). |
| `SW_PawnLevel.png` | Level plate (79x40). |
| `levelDigits.png` | Digits 0-9 side by side, 12x16 each. |

To change one without building, put the PNG in the `system` folder and point the key in the ini at it (for example `SkinImage=MyBackground.png`). To change the default, replace the PNG in `dll/skin/` and build the DLL again. If the size or the drawing changes, adjust the positions (`SkinX`, `SkinRadius`, `DigitsX` and so on).

---

## Building the DLL

Needs [zig](https://ziglang.org) 0.16 or newer (used as the C compiler for 32-bit Windows; the images are embedded with C23 `#embed`).

```
cd dll
build.bat                                   (only builds dll\PlayerFace.dll)
build.bat "C:\path\to\client\system"        (builds and copies the DLL and the ini there)
```

If `zig` is not in the `PATH`, set the `ZIG` variable to the full path of `zig.exe`.

| Path | Content |
|---|---|
| `src/main.c` | Entry, `PlayerFace.ini`, log, hooks, portrait, posture, light, images, mouse. |
| `skin/` | Images built into the DLL. |
| `tools/add_import.py` | Adds `PlayerFace.dll` to the import table of `l2.exe`. |
| `minhook/` | MinHook, used for the function hooks. |

---

## Troubleshooting

Set `Log=1` in `PlayerFace.ini` and look at `system/PlayerFace.log`:

| Line in the log | Meaning |
|---|---|
| `ready` | All the hooks are in place. |
| `game window: ...` | The game window was found (click and drag). |
| `image built-in: WxH` / `image file: WxH` | An image was loaded. |
| `idle pose: ...` | The standing pose was learned. |
| `moved to X, Y` | The new position was saved in the ini. |
| `export not found: ...` / `hook of ... failed` / `skin pool function not found` | The client has another version of `Engine.dll` / `Core.dll`. |
| `image not read: ...` | The image file does not exist or is not PNG/BMP. |
| `head bone not found ...` | The head bone was not found; the portrait uses `HeadZ`. |

If the portrait does not show, check:

- `l2.exe` imports `PlayerFace.dll`: with `Log=1`, the log file must exist;
- `Enabled=1` and the position (`PosX`, `PosY`) is inside the screen;
- right after entering the game, the portrait shows the live animation until the character stands still for 1 second out of combat.

---

## Credits

- Images from the Garden interface status window.
- [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu (BSD 2-Clause, see `dll/minhook/LICENSE.txt`). Changed here so that `MH_EnableHook` walks only the threads of the game process (`NtGetNextThread`), instead of a Toolhelp list of every thread in the system, which froze the game for ~100 ms on each hook.
- See also [ArmorGlow](https://github.com/felipeschustersc/ArmorGlow) and [RankIcons](https://github.com/felipeschustersc/RankIcons).
