# ViCore 1.2

ViCore.dll is the shared runtime for VI Mods. Each overlay ZIP includes the same copy. Install it next to the mod DLLs in the mods folder beside vodka.exe. Keep a single ViCore.dll from the same build as your mods. It has no menu, instrumentation or GPS display of its own.

ViCore owns the script scheduler, the offline Scarlett 1.0.2.1 profile, vehicle telemetry and a single DirectX 12 overlay. Director, Fitment, Coastline, Meridian and ScooterPreview are independent. Remove any one of those DLLs with the game closed to disable just that feature.

When upgrading, replace older Coastline and ScooterPreview DLLs together or remove whichever you no longer use. Coastline 1.3.2 and earlier carried their own overlay host. ViCore skips startup if it finds that host. Avoid running another VISE or ViceHook instance. If the overlay stays hidden, check ViCore.log for a matching game profile, a running script tick and renderer startup.

The optional ScooterPreview studio runs locally and is separate from the runtime. No photos, local cache or game archives are part of ViCore.
