# ScooterPreview 1.2

An independent Windows x64 mod for the Vodka story-mode runner. The top-right preview appears automatically when you highlight a recognized vehicle in the centered Scooter Bros list. Move to a different vehicle to change it. Leave the list to hide it. The card is click-through and takes no controller buttons.

## Install or remove

Extract both **ScooterPreview.dll** and its **ScooterPreview** folder to the same mods directory beside vodka.exe. The AmericasLauncher source build normally uses `%LOCALAPPDATA%\AmericasLauncher\sources\vodka\target\release\mods`. The folder contains models.tsv and 317 locally rendered model thumbnails. Leave the folder name unchanged. Start Vodka with native mods enabled. The mod works independently of Coastline. To disable, close Vodka and move ScooterPreview.dll out of mods. The image folder is safe to retain.

If Coastline is installed, use **Coastline 1.2.1 or newer** with this release. The two mods share one DirectX 12 frame hook. Keep both DLL filenames unchanged. To run ScooterPreview alone, omit Coastline.dll. It then starts its own DX12 hook. An older Coastline host, another VISE host or ViceHook may prevent it starting.

## Paint and shadows

The preview renderer gives each model a consistent paint finish. The selection identifies the model name, which does not tell the mod which paint item is fitted to your stored vehicle. The DLL never changes your game, garage or save. Duplicate cars with the same model name share a preview.

For a custom finish, edit **ScooterPreview/Paint.ini** and uncomment a line under **[Paint]**. For example, `comet7=1763D4` sets the Comet S2 to blue. Use the ID from the first column of **models.tsv** followed by a six-digit sRGB hex color. Highlight a different model and return to reload the color. Comment out or remove a line to restore its default. Back up custom settings before replacing the folder.

The renderer estimates paint coverage using the original studio shader. Some trim may pick up the body color. Shadows follow the projected wheel contacts. When the renderer cannot identify a convincing wheel pair it skips the shadow. The corner decorations have been removed.

## Scope and diagnostics

- Version 1.2 reads a center crop of the game render target just before the HUD pass and draws the card into the game frame. No desktop capture, floating preview window or input monitoring is involved. It waits for a completed GPU fence before mapping the image. Label processing happens on a worker. Frame pixels stay in memory and the mod does not transmit data or save screenshots.
- The hook supplies pixels. The visible selection is still determined by the outlined row and Windows OCR. No unverified garage offsets are used. The phone must show a legible model name. On the tested runner the game uses a 1920 by 1080 RGBA8 swap chain.
- Check the newest **[1.2] Starting** block of **ScooterPreview.log** beside the DLL. It records the hook mode, first frame, GPU readback, outline detection, catalog match and first card submission. A missing stage helps isolate failures. A submission records a draw request and cannot prove what was visible on your display.
- The English OCR language component of Windows is recommended. Check the log if no preview appears. The phone must be centered as in the tested English vehicle list. A partially visible border, glare, camera motion, another language or unusual text can prevent a match. Similar names can be mistaken for each other. A row without a model name cannot identify a specific variant.
- The images are stock model illustrations rendered from local model geometry, with model-specific shading and stand-in wheels. Saved colors, custom parts, condition and license plates are unavailable.
- An optional **ScooterPreview/aliases.tsv** file can map alternate visible names. Use UTF-8 with the model ID from models.tsv, a single tab, then the visible label on each line. Restart to reload. New models can be added with a corresponding transparent 432 by 224 PNG and a tab-separated row in models.tsv. Fields in order are model ID, full name, phone name, manufacturer and category. Use lowercase ASCII letters, numbers, underscores or hyphens for the ID.
- Offline tests rendered all 317 cards and recognized the Comet S2 frame at 1080p and resized to 720p and 1440p. A hidden DX12 WARP swap-chain test used a separate test host and checked the resulting top-right pixels. Actual gameplay, frame generation and full garage coverage still need live verification.

## Build and assets

Use the [build guide](https://github.com/M4cs/vi-mods/blob/master/docs/BUILD.md) to compile the DLL and run the card tests. The release includes a stock set of rendered thumbnails from `assets/ScooterPreview`. No game archives, raw geometry, game textures, saves or personal screenshots are included. Keep any custom paint overrides and OCR test captures local.

The optional thumbnail toolchain uses [SixNG 0.49.0](https://github.com/holdmysocks/SixNG) separately under GPL-3.0-only. The DLL does not link to it. To regenerate thumbnails locally, place the SixNG source built in release mode in `mods/sixng` and the local index folder in `mods/sixdata`. Use the SixNG CLI to index data, levels and packs from your own installation and write the vehicle catalog to `mods/data/vehicles/vehicles.json`. Then run `generate.ps1 -Game <game-directory>` from this mod directory in a Visual Studio x64 developer shell with Python, NumPy and Rust. This updates the rendered images and catalog in the assets directory.
