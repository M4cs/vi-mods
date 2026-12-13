# Fitment 1.0

Adjust your current car in offline story mode on Windows x64, Vodka and Scarlett 1.0.2.1. Changes use live suspension and wheel geometry. Only explicit saves write a profile. Your game save stays untouched.

## Install

Close Vodka and put Fitment.dll and the matching ViCore.dll in the mods folder beside vodka.exe. Keep one copy of ViCore. No other feature mod is needed. Avoid using another stance or wheel editor on the same car.

## Tune a car

1. Park in the driver's seat of a four-wheel car with a readable plate. Press **F1**.
2. Choose both axles, front or rear on the first row. Use the D-pad, left stick or arrow keys to navigate and adjust. **A** or **Enter** resets an individual setting. Hold a direction to repeat.
3. Choose **Save for this car** and press **A** or **Enter**. **B**, Backspace or **F1** closes the panel. Unsaved changes remain live until you re-enter the car. Use **Revert to saved** to cancel them immediately.
4. To remove a setup, select **Return to stock** and then **Save for this car**. Stock means the original setup captured when the vehicle was first seen, including native upgrades.

| Control | Range | Effect |
| --- | --- | --- |
| Ride height | ±200 mm | Front and rear suspension height in 2 mm steps |
| Camber | ±15° | Negative values lean the tops inward, in 0.1° steps |
| Wheel offset | ±100 mm | Per side, in 1 mm steps. Positive moves each wheel outward |
| Wheel width | 75–150% | Wheel and tire thickness |
| Diameter | 75–120% | Rim and tire together, including contact radius |
| Parked drop | Off to 80 mm | Extra drop after 1.8 seconds stopped, raised automatically as you move |

Try small changes first. Large offsets and low clearances can cause clipping. Wheel dimensions affect contact geometry and handling. Parked drop uses the same height limits. It can activate at traffic lights. There are no spring-rate or damper adjustments.

## Profiles and compatibility

Fitment stores one profile per model and normalized plate in `mods/Fitment/Profiles`. Identical model and plate pairs share a profile. A replacement plate changes the key. Respawn after a plate change. Unreadable plates, unsupported rigs, bikes, active native lowered-suspension mode and incompatible game builds can prevent editing. Check `mods/Fitment/Fitment.log` for details. The game thread verifies the driver and live rig before writing. The menu schematic illustrates relative adjustments.

To uninstall, remove Fitment.dll with the game closed. Keep ViCore.dll if you use other VI Mods. Removing the DLL leaves your local profiles intact.

The geometry and profile code adapts [VI-Stance by embrayage and contributors](https://github.com/embrayage/VI-Stance/tree/ce28e30c926759d9933d410104c9a10ada4574b2) under the MIT license. See VI-Stance-LICENSE.txt in the ZIP.
