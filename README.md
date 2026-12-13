# VI Mods

[![Windows releases](https://github.com/M4cs/vi-mods/actions/workflows/release.yml/badge.svg?branch=master)](https://github.com/M4cs/vi-mods/actions/workflows/release.yml) [![Latest release](https://img.shields.io/github/v/release/M4cs/vi-mods?label=download&color=167c70)](https://github.com/M4cs/vi-mods/releases/latest)

Independent mods for **Grand Theft Auto VI** story mode on [Vodka](https://github.com/skuza-oss/vodka). Built for Windows x64, Vodka 0.7.0 and Scarlett 1.0.2.1.

| Download | What it adds | Controls |
| --- | --- | --- |
| [Director.zip](https://github.com/M4cs/vi-mods/releases/latest/download/Director.zip) | Live cinematic camera, keyframes and rolling 30-second clips | **F11** / **F12** |
| [Fitment.zip](https://github.com/M4cs/vi-mods/releases/latest/download/Fitment.zip) | Per-car suspension, camber, offset and wheel size | **F1** |
| [Coastline.zip](https://github.com/M4cs/vi-mods/releases/latest/download/Coastline.zip) | Simple and Large vehicle instruments | **F3** |
| [Meridian.zip](https://github.com/M4cs/vi-mods/releases/latest/download/Meridian.zip) | Holographic GPS guidance | **F4** |
| [ScooterPreview.zip](https://github.com/M4cs/vi-mods/releases/latest/download/ScooterPreview.zip) | 317 vehicle previews in Scooter Bros | Automatic |
| [Pinpoint.zip](https://github.com/M4cs/vi-mods/releases/latest/download/Pinpoint.zip) | Experimental fix for repeated map confirmations | Automatic |

## Install

1. Close the game. Download the ZIPs you want. The five overlay ZIPs include **ViCore.dll**. Pinpoint runs alone. To install only one feature, download just its ZIP. Use ZIPs from the same release when combining mods.
2. Extract the contents directly into the `mods` folder beside `vodka.exe`. Keep the `ScooterPreview` folder beside `ScooterPreview.dll`. Keep one copy of ViCore. Update or remove pre-ViCore copies of Coastline and ScooterPreview. Back up any custom `Paint.ini` before upgrading.
3. Start Vodka with native mods enabled. Open one menu at a time. Use the D-pad or left stick to adjust settings and **B** to close.

For AmericasLauncher source builds, paste this path into File Explorer.

```text
%LOCALAPPDATA%\AmericasLauncher\sources\vodka\target\release\mods
```

## Director

Press **F11** for six live camera rigs and subject-relative keyframes. **Shift + Space** plays and saves a sequence automatically. Try the [18-second orbit](mods/Director/README.md#repeat-a-360-orbit) to match shots across vehicles. **Shift + H** switches between the widescreen crop and full frame. **F12** exports up to 30 seconds of silent video. Stop and press **Shift + F12** to review and trim the buffered clip. Camera changes apply during filming. **Alt + F12** saves a PNG at the full game output resolution. The supported Vodka build also triggers this from Photo Studio.

[![Director camera and clip review timelines](docs/previews/director.png)](mods/Director/)

[Controls, capture settings and limitations](mods/Director/)

## Fitment

Stop in the driver's seat and press **F1**. Adjust the front and rear axles independently, preview each change on your car, then choose **Save for this car**. The setup returns when you drive the same model and plate again. Optional parked drop lowers the car when stopped.

[![Fitment axle controls](docs/previews/fitment.png)](mods/Fitment/)

[Controls and supported vehicles](mods/Fitment/) · [Geometry credits](third_party/vi_stance/)

## Coastline

Use **F3** to select **Layout**. Simple keeps the small corner HUD. Large has 11 themes with analog and digital variants, paint accents, an optional simulated boost gauge and a live nitrous or fuel display.

[![Large analog gauges](docs/previews/analog.png)](mods/Coastline/)

[Large digital variants](docs/previews/large.png)

The dashboard changes with the vehicle. See speed, gear and RPM at a glance, with warning lights for engine damage, low fuel, burst tires and wheelspin. Pick a style yourself or let Coastline switch as you drive.

[![Six Coastline dashboard styles with example warning lights](docs/previews/coastline.png)](mods/Coastline/)

[Settings and compatibility](mods/Coastline/) · [Menu preview](docs/previews/settings.png)

## Meridian

Set a waypoint and a floating arrow follows the GPS route above the road. Adjust the color, glow, height and how early the arrow leads into a turn. Open **F4** without a route to try it out.

[![Meridian arrow in Lagoon, Sunset, Amber, Ice, Orchid and Lime](docs/previews/meridian.png)](mods/Meridian/)

[Navigation settings](mods/Meridian/) · [Motion preview (MP4)](docs/previews/meridian.mp4)

## ScooterPreview

Highlight a vehicle in the Scooter Bros list to see its model in the upper right. The preview uses the phone's focused entry and vehicle model hash. Stock illustrations are included for 317 models. For an optional in-game photo, press **F2** on the row, close the phone, frame your vehicle and press **F2** again. **Shift + F2** arms a one-time automatic photo when you enter a matching model and park in third person for three seconds. **Ctrl + F2** cancels. The optional local studio renders compatible stored parts and paint. Confirm a delivery and get in to learn the fitted parts automatically. **Ctrl + Shift + F2** learns parts from a matching vehicle on the next drive. You can assign separate images or paint to individual entries, including two copies of the same model.

<p>
  <img src="docs/previews/comet.png" alt="Comet S2 card" width="32%">
  <img src="docs/previews/alvino.png" alt="Alvino V1 card" width="32%">
  <img src="docs/previews/growler.png" alt="Growler card" width="32%">
</p>

[Selection, in-game photos and paint](mods/ScooterPreview/)

## Pinpoint

The [standalone waypoint test build](mods/Pinpoint/) checks the location returned for an empty spot on the map against the game’s cursor projection. It has no overlay. See the guide for diagnostics and limitations.

## Development

[Build from source or add a mod](docs/BUILD.md) · [All releases and checksums](https://github.com/M4cs/vi-mods/releases) · [Third-party notices](Notices.txt)

Each push to `master` builds the DLLs, runs offline checks and publishes a GitHub Release. The previews above are offline renders. Use these mods in offline story mode. Game updates can change compatibility.

Independent community project. Unaffiliated with Rockstar Games or Take-Two Interactive.
