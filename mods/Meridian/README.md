# Meridian 1.0 · Holographic GPS

Windows x64 · Vodka v0.7.0 · Scarlett 1.0.2.1 · Offline story mode

## First drive

Set a waypoint on the map, return to the road and wait for the GPS route. The arrow appears just below the compass. It turns relative to the gameplay camera, so looking behind you also turns the arrow. Once you reach the destination or clear the route it fades away. Phone activity, cutscenes and a stopped game clock can also hide it.

Press **F4** with the Coastline menu closed. Without a route you get a moving preview, even when guidance is off. Close the menu to return to normal routing. The dashboard has its own **F3** menu. You can switch off the instruments there and keep navigation.

| Action | Keyboard | Controller with menu open |
| --- | --- | --- |
| Move between rows | Up / Down | D-pad or left stick up / down |
| Change a value | Left / Right | D-pad or stick left / right |
| Toggle or advance | Right | A / Cross |
| Close | F4 | B / Circle |

Adjust while parked as some inputs can reach the game. Settings save beside the DLL in **Meridian.ini** on the first change. To rebind F4, set `FunctionKey=4` under `[Navigation]` to another number from 1 through 12 with the game closed. Avoid the dashboard key and Vodka shortcuts.

## Tuning the arrow

- **Color** cycles through Lagoon, Sunset, Amber, Ice, Orchid and Lime. **Size** runs from 55% to 180%. Adjust **Vertical offset** to clear other HUD elements. It scales with screen resolution.
- **Opacity** controls the whole hologram. **Glow** adjusts the light around the edges. Disable **Projection ring** and **Hover motion** for a quieter arrow with a steady height.
- **Look ahead** controls how far along the GPS line to aim. Raise it for earlier turn cues or lower it for close intersections. It also increases with movement speed.
- **Smoothing** defaults to 120 ms. Lower values respond faster to camera changes. Higher values soften quick changes of direction.
- **Mission routes** allows guidance from a displayed route in GPS slots 0 through 7 when there is no player waypoint. Switch it off for personal waypoints only. Missions using a different system or slot may show no guidance. A waypoint with no usable GPS points produces no arrow. During a reroute the arrow may briefly fade until the new path is available.

## Installation and removal

Keep **Meridian.dll** and **Coastline.dll** (1.3.0) together under `%LOCALAPPDATA%\AmericasLauncher\sources\vodka\target\release\mods` or the mods folder beside the active vodka.exe. Start the game through AmericasLauncher with native mods enabled. Both DLLs load on launch. Meridian shares Coastline’s game thread and DX12 renderer. ScooterPreview is optional. No Vodka rebuild is required.

With the game closed, rename Meridian.dll to Meridian.dll.disabled to remove just the arrow. For troubleshooting, check Coastline.log for “Meridian GPS and HUD callbacks ready” and then “Meridian received a valid GPS path” after setting a waypoint. Game updates may require a fresh profile. The supplied preview uses simulated turns and an enlarged arrow. Offline tests cover the local game profile, route samples, camera heading and rendering. Live gameplay still needs verification.

See the [Coastline guide](https://github.com/M4cs/vi-mods/tree/master/mods/Coastline) and Notices.txt for host compatibility and credits. The repository includes the navigation code and offline checker.
