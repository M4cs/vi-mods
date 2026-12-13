# ScooterPreview 1.6 · Native selection preview

Highlight a vehicle in the Scooter Bros list. The card in the upper right follows the focused entry and hides on empty slots or when you leave the list. The first card waits one second for the app splash. Scrolling has no added delay. Photos are optional. The mod works in offline story mode on Vodka for Windows x64 with Scarlett 1.0.2.1.

## Install

With the game closed, extract **ViCore.dll**, **ScooterPreview.dll** and the **ScooterPreview** folder together into the mods folder beside vodka.exe. The usual AmericasLauncher source path is `%LOCALAPPDATA%\AmericasLauncher\sources\vodka\target\release\mods`. Keep the names unchanged. You can share just ScooterPreview.zip. Start Vodka with native mods enabled.

For an existing 317-image catalog, replace the DLLs and leave your local folder in place. Update or remove Coastline builds older than 1.4. The included ViCore handles rendering and game data. Coastline and Meridian are optional. Remove ScooterPreview.dll with the game closed to disable this feature.

## Vehicle-specific previews

After 400 ms on a row, the mod checks its stored ID against the vehicle setup table, verifies that the kit resolves to the same model, and reads the part hashes and available paint traits. A verified primary color can tint the stock image immediately. Each setup has its own local cache key. A changed part list gets a new key.

**Automatic on delivery**. Confirm the highlighted entry with A, Enter or a left click and enter the matching vehicle within three minutes. After about a second in the driver's seat, ScooterPreview reads the fitted parts and queues a local render if Studio is configured. You can start driving immediately. A matching cached PNG is reused. No photo is taken. A different model or a cancelled selection clears the request. If two cars share a model, enter the one you called. To disable this, set `AutoLearn=0` under `[Studio]` in `ScooterPreview/Studio.ini` and restart.

**Ctrl + Shift + F2** on a highlighted entry arms a manual equipment read. Use this if the confirmation was missed. Call the vehicle, enter it in third person and park for three seconds. Choose the correct car when you have duplicates. The driver check can verify the model, but cannot distinguish two spawned cars of that model. The mod reads the fitted items without taking a photo. **Ctrl + F2** cancels. ScooterPreview.log records the result.

A newer studio PNG replaces an older photo or imported image on the card. A fresh photo can override the render. When both manual sources exist, Photos wins over Stored. The stock card remains available while rendering. Paint.ini applies to stock cards.

### Optional local studio

For a 3D render with fitted wheels, body parts and supported finishes, use the [local studio setup](https://github.com/M4cs/vi-mods/blob/master/mods/ScooterPreview/STUDIO.md). It needs a separate local index from your own game, SixNG and Blender. The ordinary ZIP includes the 317 cards, native selection, paint lookup, equipment reader and in-game photo tools. The ZIP includes the setup scripts in **StudioTools**. Follow **StudioTools/STUDIO.md** for fitted renders. Blender, SixNG, the local index and private data are excluded.

The first studio render can take tens of seconds. It runs one job at a time in a background Blender process. Later visits reuse the local PNG. A studio render approximates materials, decals and details such as brakes and plates. For the exact visible result use a photo.

## How it selects a vehicle

ScooterPreview reads the active vehicle-management controller inside the game. The focus event's row ID selects a stored record. The reader checks the current screen, section, row ID, empty flag, wrapper and model before it uses that record. It rechecks the selection after preparing the image. All lookups are read-only. Selection never uses OCR, screen capture, phone-name matching or controller tracking. Button input is used separately to recognize the delivery request. The old aliases file has no effect.

A verified model hash picks one of 317 bundled stock illustrations with a standard finish and stand-in wheels. The caption uses the catalog name. Stock cards use generic paint and parts. The phone record gives us a model and a stored ID, but no verified garage image. A photo captures the visible paint, wheels, bodywork and livery at the time of the shot. ScooterPreview does not spawn vehicles, change the camera or alter saves.

## Optional in-game photos

Highlight the exact vehicle in Scooter Bros and wait for its card. Pick a method.

| Keys | What happens |
| --- | --- |
| **F2** | Pin this entry. Close the phone, wait at least one second and frame your vehicle in the middle of the game view. Press **F2** again to take the shot. No other feature mod is required. |
| **Shift + F2** | Arm one automatic shot for this entry. Call the vehicle, get into the driver's seat in third person and hold still for three seconds with the phone closed. Uses the included ViCore. |
| **Ctrl + F2** | Cancel a pending shot. |

Each request expires after three minutes. You can scroll after arming. The destination stays on the entry you chose. For automatic capture, enter the vehicle **after** arming. The driver check matches the model and a new ride. It cannot distinguish two spawned cars of the same model. If you own duplicates, use manual capture or make sure you enter the right one. Motion, full first person, phone activity and interrupted telemetry reset the countdown.

The mod takes one wide crop of the game render target, centered for manual shots and lower for chase cameras. In-game scenery and built-in UI within that area can appear in the image. The capture happens before the mod overlays. Keep the game in focus. Watch for **Photo saved** in the upper right. Retake after changing your vehicle or to improve the angle.

Photos stay local in `ScooterPreview/Photos/<model>-<record>.png` at 816 x 423. A retake keeps the preceding photo as `.png.bak`. To revert, move the new PNG out of Photos and remove the backup's `.bak` extension. To return to your imported image or stock card, move the PNG out of Photos and reselect the vehicle. The mod never takes a photo unless armed.

## Per-vehicle images and paint

Open **ScooterPreview.log** beside the DLL. Highlight a car, then look for the key after the focus number in the latest `[1.6]` entry. A key such as `growler-00000038` combines the model ID and the game’s vehicle record ID. The example is illustrative. Use your own key.

1. To display your own image, place a PNG at `ScooterPreview/Stored/growler-00000038.png`. Create the Stored directory if needed. A wide 432 × 224 image works well. The mod preserves its aspect ratio and colors. Maximum dimensions are 4096 × 4096.
2. To recolor a stock illustration instead, edit `ScooterPreview/Paint.ini`. Use six-digit RGB colors. Individual records take priority over model defaults.

```ini
[Stored]
growler-00000038=F47A40

[Paint]
growler=236BD7
```

Move to another entry and back to reload. A save change or vehicle replacement may change or reuse the game’s record ID. Personal PNGs and overrides stay in your local installation.

## Compatibility and verification

This is a test build for Scarlett 1.0.2.1. The first matches to check in **ScooterPreview.log** are the native profile, binding registration, main list, controller and selected model. An unsupported game profile, missing row, inconsistent data or an unknown model leaves the card hidden. Verify in the game by moving through personal, impound and garage rows, then backing out. The offline fixtures cover each section, two vehicles of one model, empty entries, app exit, invalid references, image overrides, splash timing, the auto shutter, photo backups and all 317 model hashes. Photo timing and framing still need a live gameplay check.

## Build and assets

Use the [build guide](https://github.com/M4cs/vi-mods/blob/master/docs/BUILD.md) to compile the DLL and run the card tests. The release includes a stock set of rendered thumbnails from `assets/ScooterPreview`. No game archives, raw geometry, game textures, saves or personal screenshots are included. Keep personal overrides local.

The optional thumbnail toolchain uses [SixNG 0.49.0](https://github.com/holdmysocks/SixNG) separately under GPL-3.0-only. The DLL does not link to it. To regenerate thumbnails locally, place the SixNG source built in release mode in `mods/sixng` and the local index folder in `mods/sixdata`. Use the SixNG CLI to index data, levels and packs from your own installation and write the vehicle catalog to `mods/data/vehicles/vehicles.json`. Then run `generate.ps1 -Game <game-directory>` from this mod directory in a Visual Studio x64 developer shell with Python, NumPy and Rust. This updates the rendered images and catalog in the assets directory.
