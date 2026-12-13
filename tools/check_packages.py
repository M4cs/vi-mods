"""Load each release from a fresh folder in its own Windows process."""
import ctypes
import os
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

exports = {
    "ViCore": ("ViFrameHostV1", "ViDriveV1", "ViPartsV1"),
    "Coastline": ("CoastlineDrawV1",),
    "Meridian": ("MeridianFrameV1", "MeridianTickV1"),
    "ScooterPreview": ("ScooterFrameV1",),
    "Director": ("DirectorTickV1", "DirectorFrameV1", "DirectorVideoV1", "DirectorRideHeightV1"),
    "Fitment": ("FitmentTickV1", "FitmentFrameV1"),
    "Pinpoint": (),
}


def check(folder, selected):
    names = set(selected)
    if names - {"Pinpoint"}:
        names.add("ViCore")
    actual = {f.stem for f in folder.glob("*.dll")}
    assert actual == names, (names, actual)
    libs = [ctypes.WinDLL(str(folder / (n + ".dll"))) for n in sorted(names)]
    for name, lib in zip(sorted(names), libs):
        for symbol in exports[name]:
            getattr(lib, symbol)
    for name in exports.keys() - names:
        assert not ctypes.windll.kernel32.GetModuleHandleW(name + ".dll")
    if "ScooterPreview" in names:
        assert len(list((folder / "ScooterPreview").glob("*.png"))) == 317
        assert not any((folder / "ScooterPreview" / d).exists() for d in
                       ("Photos", "Stored", "Studio", "StudioCache"))
    print("Loaded", ", ".join(sorted(names)))


if __name__ == "__main__":
    if sys.argv[1] == "--check":
        check(Path.cwd(), sys.argv[2:])
    else:
        out = Path(sys.argv[1]).resolve()
        with zipfile.ZipFile(out / "ViCore.zip") as base:
            shared = base.read("ViCore.dll")
        mods = list(exports)[1:]
        for selected in [[m] for m in mods] + [mods]:
            with tempfile.TemporaryDirectory() as temp:
                for mod in selected:
                    with zipfile.ZipFile(out / (mod + ".zip")) as z:
                        assert z.testzip() is None
                        if mod == "Pinpoint":
                            assert "ViCore.dll" not in z.namelist()
                        else:
                            assert z.read("ViCore.dll") == shared
                        z.extractall(temp)
                subprocess.run([sys.executable, "-I", str(Path(__file__).resolve()), "--check", *selected],
                               cwd=temp, check=True, timeout=30)
