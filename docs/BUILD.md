# Build VI Mods

Use Visual Studio 2022 with Desktop development with C++, an x64 Windows SDK with C++/WinRT, CMake 3.24+ and Python 3.10+. The build uses the source under `third_party/` and runs without a game installation.

From the repository root in PowerShell, run each command in order.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
python tools/package.py
python tools/check_packages.py dist
```

DLLs land in `build/Release`. The offline tests load the dashboard host and Meridian in a test process, simulate telemetry and GPS routes, and render each vehicle card. To check the profile against a local game executable, run `build\Release\Check.exe` with its full path as the first argument. To check the suspension and wheel geometry against the same executable, run `build\Release\CheckFitment.exe` with its path. For the map, run `build\Release\CheckPinpoint.exe` with the same path. These optional checks read the file without starting the game. For Director, run `build/Release/CheckDirectorGPU.exe` with an optional new MP4 output path to test DX12 readback and Media Foundation via WARP. The test writes a 3840 × 2160 PNG beside the test video. Supply the full path to vodka.exe as the second argument to verify the Photo Studio provider on a read-only image mapping. The regular tests use simulated camera input and a mock host.

The packager verifies each ZIP and writes `dist/SHA256SUMS.txt`. Compare a download with its corresponding line using `Get-FileHash .\Meridian.zip -Algorithm SHA256`. The [Windows workflow](../.github/workflows/release.yml) runs on every push to `master`. Each successful run publishes a separate release tagged `build-<run>.<attempt>` at the pushed commit. Stable asset names keep the download links working.

## Add a mod

1. Create `mods/Example/README.md`, the source files and a `CMakeLists.txt` defining `add_library(Example SHARED example.cpp)`. Match the DLL target and folder names exactly. The top-level build discovers each mod directory automatically.
2. Place any required runtime files under `mods/Example/assets/` in their intended layout relative to the mods folder. Keep personal settings, test data, game files and build products out. Review the files staged for Git.
3. If the mod requires other DLLs, list all of them in [dependencies.json](../tools/dependencies.json). The overlay mods list ViCore. Pinpoint runs independently. The package test loads the runtime and each feature in isolation. Add new exported interfaces to the test as needed. Common headers live in `shared/`.
4. Register offline tests with CMake `add_test`. Build, test, then inspect `dist/Example.zip`. It includes the DLL, the mod guide named `Example.md`, notices and runtime assets.
5. Add a preview to `docs/previews/` and a download link to the [main README](../README.md). Push to `master` to publish.

## Dependencies

The repository includes the required portions of [VISE](https://github.com/letilav0/vise/tree/092db75379084363eedb95b46cee9f0905ec7589) and [Dear ImGui](https://github.com/ocornut/imgui/tree/993fa347495860ed44b83574254ef2a317d0c14f). Both carry their upstream MIT licenses. Review [ViCore host adapter](../mods/ViCore/prepare.py) when changing VISE revisions. It checks the pinned source before generating the runtime.

Fitment uses the [VI-Stance geometry and profile library](../third_party/vi_stance/) under the MIT license.

The [optional thumbnail adapter](../mods/ScooterPreview/geometry.rs) uses SixNG separately under [GPL-3.0-only](../mods/ScooterPreview/GPL-3.0.txt). Neither normal builds nor the DLLs require SixNG.
