# VI Mods

[![Windows releases](https://github.com/M4cs/vi-mods/actions/workflows/release.yml/badge.svg?branch=master)](https://github.com/M4cs/vi-mods/actions/workflows/release.yml) [![Latest release](https://img.shields.io/github/v/release/M4cs/vi-mods?label=download&color=167c70)](https://github.com/M4cs/vi-mods/releases/latest)

Small HUD mods for **Grand Theft Auto VI** story mode on [Vodka](https://github.com/skuza-oss/vodka). Built for Windows x64, Vodka 0.7.0 and Scarlett 1.0.2.1.

| Download | What it adds | Controls |
| --- | --- | --- |
| [Coastline.zip](https://github.com/M4cs/vi-mods/releases/latest/download/Coastline.zip) | Six vehicle-specific dashboards | **F3** |
| [Meridian.zip](https://github.com/M4cs/vi-mods/releases/latest/download/Meridian.zip) | Holographic GPS guidance, includes Coastline | **F4** |
| [ScooterPreview.zip](https://github.com/M4cs/vi-mods/releases/latest/download/ScooterPreview.zip) | 317 vehicle previews in Scooter Bros | Automatic |

## Install

1. Close the game. Download the ZIPs you want. **For all three mods, get Meridian and ScooterPreview.**
2. Extract the contents directly into the `mods` folder beside `vodka.exe`. Keep the `ScooterPreview` folder beside `ScooterPreview.dll`. Back up any custom `Paint.ini` before upgrading.
3. Start Vodka with native mods enabled. Open one menu at a time. Use the D-pad or left stick to adjust settings and **B** to close.

For AmericasLauncher source builds, paste this path into File Explorer.

```text
%LOCALAPPDATA%\AmericasLauncher\sources\vodka\target\release\mods
```

## Coastline

The dashboard changes with the vehicle. See speed, gear and RPM at a glance, with warning lights for engine damage, low fuel, burst tires and wheelspin. Pick a style yourself or let Coastline switch as you drive.

[![Six Coastline dashboard styles with example warning lights](docs/previews/coastline.png)](mods/Coastline/)

[Settings and compatibility](mods/Coastline/) · [Menu preview](docs/previews/settings.png)

## Meridian

Set a waypoint and a floating arrow follows the GPS route above the road. Adjust the color, glow, height and how early the arrow leads into a turn. Open **F4** without a route to try it out.

[![Meridian arrow in Lagoon, Sunset, Amber, Ice, Orchid and Lime](docs/previews/meridian.png)](mods/Meridian/)

[Navigation settings](mods/Meridian/) · [Motion preview (MP4)](docs/previews/meridian.mp4)

## ScooterPreview

Highlight a vehicle in the Scooter Bros list to see its model in the upper right. The preview uses the phone's focused entry and vehicle model hash. Stock illustrations are included for 317 models. For an optional in-game photo, press **F2** on the row, close the phone, frame your vehicle and press **F2** again. **Shift + F2** arms a one-time automatic photo when you enter a matching model and park in third person for three seconds with Coastline 1.3.2 or later. **Ctrl + F2** cancels. You can assign separate images or paint to individual entries, including two copies of the same model.

<p>
  <img src="docs/previews/comet.png" alt="Comet S2 card" width="32%">
  <img src="docs/previews/alvino.png" alt="Alvino V1 card" width="32%">
  <img src="docs/previews/growler.png" alt="Growler card" width="32%">
</p>

[Selection, in-game photos and paint](mods/ScooterPreview/)

## Development

[Build from source or add a mod](docs/BUILD.md) · [All releases and checksums](https://github.com/M4cs/vi-mods/releases) · [Third-party notices](Notices.txt)

Each push to `master` builds the DLLs, runs offline checks and publishes a GitHub Release. The previews above are offline renders. Use these mods in offline story mode. Game updates can change compatibility.

Independent community project. Unaffiliated with Rockstar Games or Take-Two Interactive.
