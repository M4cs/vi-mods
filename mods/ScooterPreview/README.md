# ScooterPreview 1.3 · Native selection preview

Highlight a vehicle in the Scooter Bros list. The card in the upper right follows the focused entry and hides on empty slots or when you leave the list. The mod takes no input and works in offline story mode on Vodka for Windows x64 with Scarlett 1.0.2.1.

## Install

With the game closed, extract **ScooterPreview.dll** and its **ScooterPreview** folder together into the mods folder beside vodka.exe. The usual AmericasLauncher source path is `%LOCALAPPDATA%\AmericasLauncher\sources\vodka\target\release\mods`. Keep both names unchanged. Start Vodka with native mods enabled.

If upgrading from 1.2 with the 317-image catalog, replace only the DLL to preserve local paint settings. The DLL works on its own or shares the DX12 frame callback with Coastline 1.2.1 or later. To disable the preview, close the game and move the DLL out of mods.

## How it selects a vehicle

Version 1.3 reads the active vehicle-management controller inside the game. The focus event's row ID selects a stored record. The reader checks the current screen, section, row ID, empty flag, wrapper and model before it uses that record. It rechecks the selection after preparing the image. All lookups are read-only. No OCR, image readback, phone-name matching or controller tracking is used. The old aliases file has no effect.

A verified model hash picks one of 317 bundled stock illustrations with a standard finish and stand-in wheels. The caption uses the catalog name. The game’s exact paint, modifications, livery, condition and plate are not automatically reproduced. ScooterPreview does not spawn vehicles, change the camera or alter saves.

## Per-vehicle images and paint

Open **ScooterPreview.log** beside the DLL. Highlight a car, then look for the key after the focus number in the latest `[1.3]` entry. A key such as `growler-00000038` combines the model ID and the game’s vehicle record ID. The example is illustrative. Use your own key.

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

This is a test build for Scarlett 1.0.2.1. The first matches to check in **ScooterPreview.log** are the native profile, binding registration, main list, controller and selected model. An unsupported game profile, missing row, inconsistent data or an unknown model leaves the card hidden. Verify in the game by moving through personal, impound and garage rows, then backing out. The offline fixtures cover each section, two vehicles of one model, empty entries, app exit, invalid references, image overrides and all 317 model hashes. Live operation still needs confirmation.

## Build and assets

Use the [build guide](https://github.com/M4cs/vi-mods/blob/master/docs/BUILD.md) to compile the DLL and run the card tests. The release includes a stock set of rendered thumbnails from `assets/ScooterPreview`. No game archives, raw geometry, game textures, saves or personal screenshots are included. Keep personal overrides local.

The optional thumbnail toolchain uses [SixNG 0.49.0](https://github.com/holdmysocks/SixNG) separately under GPL-3.0-only. The DLL does not link to it. To regenerate thumbnails locally, place the SixNG source built in release mode in `mods/sixng` and the local index folder in `mods/sixdata`. Use the SixNG CLI to index data, levels and packs from your own installation and write the vehicle catalog to `mods/data/vehicles/vehicles.json`. Then run `generate.ps1 -Game <game-directory>` from this mod directory in a Visual Studio x64 developer shell with Python, NumPy and Rust. This updates the rendered images and catalog in the assets directory.
