# Pinpoint 0.1 · Map waypoint test build

For offline story mode, Vodka v0.7.0 on Windows x64 and Scarlett 1.0.2.1. Experimental workaround for repeated confirmations when placing a waypoint on open ground.

Extract **Pinpoint.dll** beside the other DLLs in the **mods** folder next to vodka.exe. It runs independently, with no ViCore, controller remapper or launcher changes. Restart Vodka and open the world map. Use the normal waypoint button once. To remove the mod, close the game and remove Pinpoint.dll. Avoid combining it with another fix for the same map function.

## What it does

The map queues a cursor pick and checks a GPU result later. Pinpoint saves the game's own map-plane projection at the time of the request. On confirmation it substitutes that point if the result is empty, invalid, or more than 24 world units away in the horizontal plane. This experimental threshold keeps nearby terrain picks intact. The map plane can differ from the ground, especially on steep terrain, angled views and stacked roads. A discrepancy alone cannot prove a stale GPU read.

The two callbacks use the game's existing request and confirmation functions. No artificial button presses. The native handler still checks game restrictions and controls marker placement, route selection and sound. Pinpoint ignores icon targets, interior maps, secondary actions, unmatched requests and results older than 1.2 seconds. A build or code mismatch leaves it inactive.

## Verify

1. With no waypoint active, choose a road away from icons. Press A or Cross once, wait for the route and check the destination against the cursor.
2. Move to another part of the map. Repeat with three widely separated points. Include a zoom change.
3. Check an existing marker, waypoint removal and cancel. Confirm each still behaves normally. Try Enter and a mouse click separately if available.
4. Check **Pinpoint.log** in mods. Each free cursor request should have a confirmation. The log describes corrections without saving coordinates. If there is no request, the problem starts before the coordinate lookup. A matched result with no route points to a later failure. A request without a confirmation indicates a different failure in the lookup.

For a comparison run, create **Pinpoint.ini** beside the DLL containing the following, then restart. Remove the file or set the value to 0 to re-enable correction.

```ini
[Pinpoint]
ObserveOnly=1
```

The offline tests cover decision logic, including simulated stale results. In a Vodka 0.7.0 session on an Xbox controller, the first three picks had missing positions. With correction active, two widely separated roads were confirmed to work on the first press. DualSense and stacked roads still need separate verification.
