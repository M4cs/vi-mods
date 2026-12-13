"""Build installable ZIPs from a tested x64 Release build."""
import argparse
import hashlib
import json
import re
import struct
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[1]
MODS = ROOT / "mods"


def check_cards(folder):
    rows = (folder / "models.tsv").read_text(encoding="utf-8").splitlines()
    ids = [row.split("\t")[0] for row in rows]
    images = {p.stem for p in folder.glob("*.png")}
    if len(ids) < 317 or len(ids) != len(images) or set(ids) != images:
        raise ValueError("ScooterPreview catalog and thumbnail set disagree")
    for file in folder.glob("*.png"):
        header = file.read_bytes()[:24]
        if not header.startswith(b"\x89PNG\r\n\x1a\n") or struct.unpack(">II", header[16:]) != (432, 224):
            raise ValueError(f"Invalid thumbnail {file}")
    if not (folder / "Paint.ini").is_file():
        raise ValueError("Missing paint template")


def package(name, dependencies, binary_dir, out):
    files = {"Notices.txt": ROOT / "Notices.txt"}
    if name == "ScooterPreview":
        for tool in ("STUDIO.md", "prepare_studio.py", "models.py", "studio_render.py"):
            files[f"StudioTools/{tool}"] = MODS / name / tool
    if name == "Fitment":
        files["VI-Stance-LICENSE.txt"] = ROOT / "third_party/vi_stance/LICENSE"
    for mod in [name, *dependencies]:
        dll = binary_dir / f"{mod}.dll"
        if dll.read_bytes()[:2] != b"MZ":
            raise ValueError(f"Bad DLL {dll}")
        files[dll.name] = dll
        files[f"{mod}.md"] = MODS / mod / "README.md"
        assets = MODS / mod / "assets"
        for file in sorted(assets.rglob("*")):
            if file.is_file():
                entry = file.relative_to(assets).as_posix()
                if mod == "ScooterPreview" and (entry.lower().startswith(("scooterpreview/stored/", "scooterpreview/photos/", "scooterpreview/studio/", "scooterpreview/studiocache/"))
                                                or entry.lower() == "scooterpreview/aliases.tsv"):
                    continue
                if entry in files or file.is_symlink() or file.suffix.lower() in {".log", ".pdb", ".dll", ".exe"}:
                    raise ValueError(f"Unexpected asset {file}")
                files[entry] = file

    archive = out / f"{name}.zip"
    with ZipFile(archive, "w", compression=ZIP_DEFLATED, compresslevel=7) as z:
        for entry, file in files.items():
            z.write(file, entry)
    with ZipFile(archive) as z:
        if z.testzip() or any(z.read(entry) != file.read_bytes() for entry, file in files.items()):
            raise ValueError(f"Verification failed for {archive}")
    print(f"{archive.name}  {len(files)} files")
    return hashlib.sha256(archive.read_bytes()).hexdigest() + "  " + archive.name


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bin", type=Path, default=ROOT / "build/Release")
    parser.add_argument("--out", type=Path, default=ROOT / "dist")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    check_cards(MODS / "ScooterPreview/assets/ScooterPreview")
    names = sorted(f.parent.name for f in MODS.glob("*/CMakeLists.txt"))
    dependencies = json.loads((ROOT / "tools/dependencies.json").read_text())
    if not set(dependencies).issubset(names):
        raise ValueError("Unknown package in dependencies.json")
    checksums = []
    for name in names:
        deps = dependencies.get(name, [])
        if not re.fullmatch(r"[A-Za-z0-9_-]+", name) or not set(deps).issubset(names):
            raise ValueError(f"Invalid mod name or dependency for {name}")
        checksums.append(package(name, deps, args.bin, args.out))
    (args.out / "SHA256SUMS.txt").write_text("\n".join(checksums) + "\n", encoding="ascii", newline="\n")


if __name__ == "__main__":
    main()
