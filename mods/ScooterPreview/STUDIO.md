# Local vehicle studio

This add-on builds transparent previews on demand from your own game files. Each new setup can occupy several hundred MB of temporary space and take tens of seconds. The game continues displaying its normal card until a PNG is ready.

## Prepare once

Use Blender 5.0 at the standard Windows installation path, Python 3.10+, and the Windows CLI from [SixNG 0.49.0](https://github.com/holdmysocks/SixNG). Use this repository's version of studio_render.py. The studio runs that script with Blender in background mode. Only install code you trust.

Close the game and open PowerShell 7 in the extracted StudioTools folder or the source mods/ScooterPreview folder. Set the first three paths for your own machine. The commands create local indexes and per-model lookup data. They leave the game files untouched.

```powershell
$game = 'E:\GTAVI\Grand Theft Auto VI\game'
$mods = "$env:LOCALAPPDATA\AmericasLauncher\sources\vodka\target\release\mods"
$six = 'C:\Tools\SixNG\sixng.exe'
$root = Join-Path $mods 'ScooterPreview\Studio'
New-Item -ItemType Directory -Path $root -Force | Out-Null
& $six --game $game --work $root index data packs levels
if ($LASTEXITCODE) { throw 'Index failed' }
& $six --game $game --work $root vehicles -o $root
if ($LASTEXITCODE) { throw 'Vehicle catalog failed' }
python ./prepare_studio.py --index "$root\index" --vehicles "$root\vehicles\vehicles.json" --output "$root\models"
if ($LASTEXITCODE) { throw 'Model lookup failed' }
Copy-Item ./studio_render.py $root
@{data=$root; sixng=$six; game=$game} | ConvertTo-Json | Set-Content -Encoding utf8 "$root\local.json"
```

Use PowerShell 7 for UTF-8 without a byte order mark. To turn off background rendering, rename local.json to local.json.disabled with the game closed. The saved cards will continue to work.

## Fit and refresh

Hover a stored vehicle in Scooter Bros. The reader checks the kit against the selected model and hashes the parts and paint into a cache key. Previously seen setups can reuse the rendered image. The default delivery flow reads the fitted setup automatically when you confirm the row and first enter a matching car. There is no need to stop. If confirmation was missed, press **Ctrl + Shift + F2** on the row, call the correct vehicle and park it in third person for three seconds. Check ScooterPreview.log for the fitted part count. This fallback checks the model and new ride. Take special care with two cars of one model.

The renderer uses the installed item IDs and the nearest preset as a base. It resolves wheel names, visible part models, stock switches and primary and secondary paint where available. Preset decals are included only for an exact item match. Some meshes, plate text, finishes, sticker placement, brake fittings and wear may differ from gameplay. A newer render supersedes an older manual image. An explicit new photo takes priority again.

Keep Studio, StudioCache, Photos and Stored private. An error file beside a recipe in StudioCache contains the local failure reason. Restart the game after fixing a dependency to retry. Send friends the standard ScooterPreview.zip only.
