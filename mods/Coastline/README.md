# Coastline 1.4 · Driving HUD

Windows x64 • Vodka v0.7.0 • GTA VI Scarlett 1.0.2.1 • Offline story mode

## Use

With the game closed, place **Coastline.dll** and the included **ViCore.dll** inside the **mods** folder next to vodka.exe. For an AmericasLauncher source build this is typically `%LOCALAPPDATA%\AmericasLauncher\sources\vodka\target\release\mods`. Launch through AmericasLauncher as usual with native mods enabled. Press **F3** when the game is running. Select **Lamp test** to preview the instruments even while on foot. Close the menu to end the preview.

| Action | Keys | With Num Lock |
| --- | --- | --- |
| Open or close | F3 | F3 |
| Previous or next row | Page Up / Page Down | 8 / 2 on the numpad |
| Previous or next value | Home / End | 4 / 6 on the numpad |

While F3 is open, use the D-pad or left stick to navigate. Left and right adjust values. A (Cross) advances or toggles a value. B (Circle) closes the menu. XInput pads and SDL3 pads already open in Vodka are supported. The menu requests that the game ignore overlapping controls while open. Some controller actions may still pass through, so adjust settings while parked. The menu leaves input alone when closed.

Changes apply immediately. The first change creates **Coastline.ini** beside the DLL. For a different function key, add `FunctionKey=3` under `[Dashboard]` and change 3 to the desired number from 1 through 12 with the game closed. F5 through F10 already have functions in Vodka. Coastline uses its own settings and artwork.

Default settings are automatic styling, bottom right, mph, full opacity, 100% scale, automatic hiding and a 10% fuel reserve. The menu also offers all four corners, km/h, 70–150% scale, 40–100% opacity and a 5–25% fuel threshold. An explicit style overrides automatic styling until changed back.

## Layout and gauges

**Simple** is the compact default. Choose **Layout > Large** for the expanded cluster. All toggles save in Coastline.ini. Use **Lamp test** to preview them on foot.

| F3 setting | Effect in Large |
| --- | --- |
| Large theme | Automatic uses model and vehicle class with the instrument style. Choose one of 11 themes to override it. |
| Analog dials | Automatic chooses needles for City, Tuner, Heritage, Muscle, Superbike and Grand touring. Track, Electric, Digital, Off-road and Heavy duty use digital scales. On and Off force the presentation for any theme. |
| Speed dial | Show a second analog speedometer. The numerical speed stays on the tachometer. |
| Simulated boost | Optional visual estimate from RPM, acceleration, gear shifts, wheelspin and nitrous use. The 0 to 20 PSI scale is simulated even on naturally aspirated engines. Electric omits it. |
| Nitrous / fuel | Shows nitrous remaining as a fraction of live capacity. The gauge pulses while spraying and switches to fuel when a valid nitrous tank is unavailable. It hides if neither value is available. |
| Match paint | Reads the installed primary and secondary paint items. Dark shades are lightened. A neutral or unavailable finish keeps the theme accent. Redline and warning colors stay fixed. |

Automatic tuning examples include the Elegy and Penumbra FF in Tuner, the Emerus in Track, the Growler in Grand touring and the Dominator Buggy in Off-road. These are style choices. The layouts never modify handling or equipment.

[Analog preview](https://github.com/M4cs/vi-mods/blob/master/docs/previews/analog.png) and [digital preview](https://github.com/M4cs/vi-mods/blob/master/docs/previews/large.png) use sample telemetry.

## Fine positioning

Choose **Corner** first. Changing it clears both offsets. The new default places the lower edge of the instruments about 34 pixels from the bottom on a 1080p display. **Horizontal offset** moves left or right. For **Vertical offset**, left moves up and right moves down. Tap for two layout units, hold for faster movement, or press A (Cross) to reset the selected axis. Settings scale with screen size. The HUD stops at screen edges. The menu moves to the opposite side when needed. Position, size and transparency controls show sample numbers while on foot.

**Background fade** starts at 30% and ranges from Off to 50% in 5% increments. The shade is transparent at the top and reaches the selected strength behind the lower RPM and speed unit labels, with feathered edges. The saved Backdrop setting overrides this default. **Opacity** adjusts the whole dash. The numbers retain small edge shadows for daylight. The new pause check watches for the game timer to stop for over 165 ms. It may also hide the instruments when simulation stalls, and cannot catch menus that leave this timer running.

## What the instruments show

Coastline checks that the player occupies the driver's seat of a supported motor vehicle. Model hashes come from a 329-entry catalog that includes excluded vehicles. Model variants and vehicle families determine the era. The game does not supply a reliable model year through this interface.

| Style | Examples | Design |
| --- | --- | --- |
| Modern | Jubilee, Asterope 2, contemporary sedans | Horizontal tach and mint gear ring |
| Sport | Emerus, Comet 7, newer performance cars | Slanted pink shift band and ring |
| Classic | Phoenix, Buccaneer, older pickups | Warm analog tach with a live needle |
| Retro | Ruiner, Futo, Comet Retro | Green segments and bracketed gear |
| Utility | Bison, commercial trucks, off-road vehicles | Amber bars and a boxed gear |
| Motorcycle | Sanchez, Carbon RS | Sweeping tach and shift marker |

The game provides speed and RPM. The mod reads the engaged gear and engine limit from vehicle components on the game thread using build-specific checks. R is reverse and N is neutral. If a gear cannot be resolved, the indicator falls back to D or R based on motion. Missing RPM is shown as two dashes. If an engine limit is missing, the tach uses a style-specific scale. An unknown model uses the game's bike or road-vehicle flags.

| Amber symbol | Trigger |
| --- | --- |
| Engine | Engine health at or below 50% |
| Fuel pump | Fuel remaining at or below the selected reserve. No lamp for unavailable or zero-capacity tanks. |
| Tire with exclamation mark | A burst tire reported by the game |
| Car with skid marks | Burnout reported by the game or sustained excess revs relative to road speed in the same gear. The symbol flashes and holds briefly. |

The wheelspin estimate learns a rolling RPM-to-speed ratio per forward gear. It can miss the first slip before it has a baseline, and clutch slip can resemble wheelspin.

## Calls and texts

With **Hide for phone & alerts** on, phone tasks, active phone use and changes in phone mode hold the dash back for three seconds after the last signal. Queued HUD messages hold it back for two seconds. A new alert extends the wait. This also applies to the settings preview.

Some incoming texts and typing banners bypass the message queue. While driving, the mod checks a small lower-right region of the game frame before drawing the instruments. It looks for the shape of bright text on a darker background in consecutive samples, then waits 1.1 seconds after the last match. It never reads the words, captures the desktop, saves images or sends pixels anywhere.

The visual check supports standard RGBA8, BGRA8 and RGB10A2 targets. Small, low-contrast or relocated text may be missed. Other corner prompts or high-contrast scenery can occasionally hide the dash. The F3 menu shows the current status. Turn **Hide for phone & alerts** off to disable both the alert suppression and the corner check.

## Meridian navigation

Keep the optional Meridian.dll beside Coastline.dll for top-center GPS guidance. Press **F4** while the dashboard menu is closed to see the preview and customize it. The two menus save independently. See Meridian.md for details.

## ScooterPreview compatibility

ViCore serves the dashboard and optional ScooterPreview independently. Each ZIP includes the same runtime.

## Compatibility and removal

- No Vodka source or executable rebuild is needed. No game archives, save files, old dash assets or launcher settings are edited. ViCore provides the shared VISE host, DX12 renderer, model catalog and game profile. It uses Windows fonts. It registers game-thread and rendering callbacks in memory while the game runs.
- Use stock Vodka without another copy of VISE or ViceHook controlling the same script thread. ViCore skips startup if it sees either host already loaded. A different load order can still cause conflicts.
- **ViCore.log** beside the DLL records profile matching, native verification, renderer startup and detected models. Check for “ViCore DX12 HUD installed” and “script-thread inline hook installed”. If there is no log, check the active runner folder, write access and native mod loading. A launcher update that replaces the runner folder may require copying the DLL again. A different game build may require a new profile.
- To disable it, close the game and move Coastline.dll out of mods or rename it to Coastline.dll.disabled. The .ini and .log files can be kept or discarded. The older exe-based dashboard is independent.
- Offline checks verify the installed game file's profile and native identities. They do not prove live gameplay, graphics compatibility or timing. Start with F3 and Lamp test, then check a car, a motorcycle, a passenger ride and an incoming phone alert. Verify a gear change and the lamps in a normal drive.

## Building

See the [build guide](https://github.com/M4cs/vi-mods/blob/master/docs/BUILD.md) for Windows build instructions, tests and release packaging.

## Credits

- [Vodka](https://github.com/skuza-oss/vodka) supplies native mod loading. The source kit contains no Vodka code or game files.
- [VISE](https://github.com/letilav0/vise/tree/092db75379084363eedb95b46cee9f0905ec7589) by letilav0 supplies the MIT SDK, native profile, model catalog, script scheduler and DX12 host. ViCore/prepare.py selects the required portions of the pinned runtime and registers the dashboard directly. See third_party/vise/LICENSE.
- [Dear ImGui 1.91.6](https://github.com/ocornut/imgui/tree/v1.91.6) supplies the drawing backend. See third_party/imgui/LICENSE.txt.
- [Manual 6](https://github.com/jackonick/Manual-6) documents the transmission fields. Coastline uses its own read-only gear lookup. No manual-shift code is included.


