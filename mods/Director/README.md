# Director 0.2.1 · live camera and instant clips

For offline story mode on Windows x64, Vodka and Scarlett 1.0.2.1. Close the game and put Director.dll and the included ViCore.dll together in the mods folder beside vodka.exe. Keep a single copy of ViCore 1.2. No other feature mod is required. Remove Director.dll with the game closed to uninstall.

## Photo Studio and full-resolution stills

Use the game's Photo Studio shutter or press **Alt + F12**. Hide any native photo controls before using the shortcut. Director copies the next game frame before mod overlays and saves an RGB PNG under **Pictures → Screenshots → GTA VI**. The filename and confirmation show its actual pixel dimensions. A screenshot can include game HUD, menus or shutter transitions that are in that frame. Check the file and the Director notice even if the game's platform gallery reports capture unavailable.

The Vodka build tested here returns an unsupported result in its screenshot provider. Director checks the capture provider IDs, object layout and exact unsupported implementation before substituting a process-local method table for the capture object. The callback requests a PNG and preserves the original return value. It does not invent a console media ID, write to game saves or patch the on-disk runner. Other builds can still use **Alt + F12** even if the Photo Studio provider is unavailable. Check `mods/Director/Director.log` for connection status.

Stills use the full presented frame, independent of video resolution. For 3840 × 2160 images, choose that output size before launching Vodka. Use a native render scale if your machine supports it. A 1080p session produces 1080p PNGs. A 10-bit display buffer is converted to 8 bits per channel. The mod does not tone-map HDR. Press **Ctrl + F12** to turn off video buffering during a demanding photo session. Stills continue to work.

## Clean widescreen

Clips default to a full-width crop that excludes the compass, money counter and minimap in the standard 1080p driving layout. Director shows the framing as bars while the live camera is open. Press **H** or **A** to hide the editing controls. The MP4 contains only the picture between the bars, 1920 × 768 from a 1920 × 1080 frame. The crop does not change game settings or hide prompts, messages or menus drawn inside that area.

**Shift + H** switches between widescreen and full frame for the current session. Review and export use the current choice even for earlier footage still in the buffer. Screenshots remain full frame.

## Make your first shot

1. Park in an open area and close the phone. Press **F11**, then **Tab** for Chase. Let the camera settle and press **K** to save its position at zero seconds.
2. Tap **]** four times to move to four seconds. Press **Tab** twice to switch from Chase to Roller. Wait a moment and press **K** again.
3. Press **Space** to move smoothly between the two shots. Start driving if desired. Keys follow your subject as it moves. **P** saves the sequence so you can reuse it on a different car.
4. **F12** saves the last 30 seconds of gameplay, including the camera move. To save a shorter clip, stop first, press **Shift + F12**, mark the section you want and press **F12**. Wait for the saved confirmation before closing Vodka.

## Live controls

| Action | Keyboard | Xbox controller while open |
| --- | --- | --- |
| Enter or leave Director | F11 | B to leave |
| Cycle camera | Tab | D-pad left / right |
| Pan and tilt | Arrow keys | Right stick |
| Move forward / back | I / M | |
| Move left / right | J / L | |
| Lower / raise | U / O | LB / RB |
| Fine / fast movement | Hold Ctrl / Shift | |
| Narrow / widen field of view | + / - | D-pad up / down |
| Roll | Comma / period | |
| Add or replace camera key | K | X |
| Seek back / forward 1 second | [ / ] | Hold left stick click, tap D-pad left / right |
| Seek by 0.25 seconds | Shift with [ / ] | |
| Play / pause camera sequence | Space | Y |
| Restart sequence and export automatically | Shift + Space | |
| Remove current key / all keys | Delete / Ctrl + Delete | |
| Return to gameplay framing | R | |
| Hide Director controls | H | A |
| Write / reload camera sequence | P / Shift + P | |
| Save current rolling clip | F12 | Right stick click |
| Exit camera | Backspace or F11 | B |

For rollers, use **Shift + Space** to restart a saved path and arm a single automatic export. Wait for the export notice before leaving Director. Moving the camera manually, seeking, pausing, changing rig or exiting cancels it. The same 30-second and 320 MiB rolling limits apply. Shorter paths leave more room for detailed scenes.

The six rigs are Free camera, Chase, Roller, Orbit, Drone and Track subject. The last one holds a stationary camera aimed at the moving subject. Aim manually in Orbit or Track subject to detach. Free camera is limited to 95 metres from the subject. Camera collision is not implemented. Allow clearance near walls. F11 and Backspace return to normal play. The camera also releases on a subject change, lost focus, phone use or cutscene when the game thread updates.

Keyframes store angles, lens and position relative to the current subject. Two or more keys enable playback. Playback uses linear timing between keys. Equal angles over equal intervals give a steady rotation. Add two identical poses at different times to hold a shot. Exterior shots aimed at the subject use an arc to avoid crossing the cabin. A project holds up to 64 keys across 30 seconds. P replaces the local file `Director/Sequence.txt`, which loads automatically on the next camera session after launch.

## Repeat a 360° orbit

Director.zip includes `Director/Presets/Fitment360.txt`. Back up any current `Director/Sequence.txt` and copy the preset to that filename. The preset uses four 4.5-second arcs at 20° per second, a 32° field of view and a 6.8 m radius. Park on level ground with at least 7 m of clearance from the centre of the car in every direction.

Press **F11**, **Shift + P**, then **Shift + Space**. Keep the game focused and wait for the saved confirmation. Press **F11** to return to gameplay. Use the same preset on another vehicle to match angles across locations. The MP4 and its CSV share a filename under `Director/Clips`. The preset works without Fitment.

## Parked shots and Fitment

Use the bundled ViCore for the scripted camera. Director checks the rendered position and field of view, retries a lost camera and returns to gameplay if the requested view stays unavailable for 2.2 seconds.

An optional one-shot cue can record and export a parked move without key presses. To prepare one, copy a saved Sequence.txt and prepend the hexadecimal model ID from a clip CSV and the driving-height hold in seconds before the existing key count. For example, a two-key cue for the Comet S2 is

```text
f061c09618df81f2 2 2
0 5.9 -1.28 -0.39 0.040 0 1.357 31
8 5.8 0.86 -0.43 0.048 0 1.718 31
```

Rows give time in seconds, local right, forward and up in metres, pitch, roll and yaw in radians, then vertical FOV in degrees. Use 2–64 keys starting at zero and ending between 1 and 25 seconds. Place the completed file at `mods/Director/Take.txt` when ready. The first eligible stationary driver of that model in focused gameplay with rolling capture enabled triggers the shot. The cue becomes `Take.played`. F11, Backspace, B, moving off or losing focus interrupts the shot.

The camera stays anchored while the suspension moves. With the updated Fitment installed and a parking drop configured, a positive hold of up to 20 seconds briefly restores driving height, then allows the usual parking delay and drop. Use zero to leave ride height alone. No profile changes are saved. A cue can match any car of the specified model. Remove a pending Take.txt before changing cars if needed.

## Review and export

**Shift + F12** opens Review while stationary. Review holds a snapshot of the buffer and suspends capture. The world continues running. Review closes if you move. Close the panel with F11, Shift + F12, Backspace or B.

| Action | Keyboard | Xbox controller |
| --- | --- | --- |
| Seek | Hold left / right, Shift for fast | D-pad left / right |
| Play or pause the selection | Space | Y |
| Set in / out | I / O | LB / RB |
| Reset selection | R | |
| Export selection | F12 | X |

Clips go to `mods/Director/Clips`. Each take includes a silent H.264 MP4 and a CSV with sample times, subject model, position, rotation, speed, camera position, angles and field of view. Rotations are in radians and field of view in degrees. The telemetry is sampled on the script tick. It is approximate and does not include other actors or the world simulation. Camera edits affect live shots. Review can trim an existing video, whose viewpoint is fixed.

## Capture and performance

- Capture starts automatically during focused gameplay. **Ctrl + F12** outside Review clears and toggles the in-memory buffer for this session. The mod writes video and motion data only when you request an export. No microphone, audio or desktop capture.
- The ring holds up to 30 seconds or 320 MiB of JPEG data. A long pause or resolution change starts a new segment. A pending export can temporarily retain another buffer of frames. One MP4 exports at a time.
- Video targets 30 fps, up to 1920 × 1080, before the optional crop. Slow frames may repeat. A worker compresses frames and Windows Media Foundation encodes exports. Capture still uses GPU bandwidth, CPU and memory. Use Ctrl + F12 if performance drops.
- ViCore captures before drawing mod overlays. Full frame includes the native HUD. 8-bit RGBA, BGRA and 10-bit RGB are supported. HDR tone mapping is not implemented. Controller input uses XInput and some controls may overlap game bindings.
- See `mods/Director/Director.log` for camera and export status. This is an experimental build. Verify camera return and a short export before filming a long session.
