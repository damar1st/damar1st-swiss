from pathlib import Path
import shutil
import struct
import zipfile

root = Path("artifacts")
out = Path("release-output")
sd = out / "sd"
source = out / "sources"
sd.mkdir(parents=True, exist_ok=True)
source.mkdir(parents=True, exist_ok=True)

def one(paths):
    paths = list(paths)
    if len(paths) != 1:
        raise RuntimeError(f"Expected one file; got {paths}")
    return paths[0]

def check_dol(path):
    data = path.read_bytes()
    if len(data) < 256:
        raise ValueError(f"Too small: {path}")
    offsets = struct.unpack_from(">18I", data)
    sizes = struct.unpack_from(">18I", data, 0x90)
    if not any(sizes) or any(off < 256 or off + size > len(data) for off, size in zip(offsets, sizes) if size):
        raise ValueError(f"Invalid DOL sections: {path}")

swiss = root / "swiss-gc"
dol = one(p for p in swiss.rglob("swiss_r*.dol") if p.parent.name == "DOL")
revision = dol.stem
check_dol(dol)
shutil.copy2(dol, sd / "swissgc.dol")
shutil.copy2(dol, out / "swissgc.dol")
apploader_zip = one(p for p in swiss.rglob("EXTRACT_TO_ROOT.zip") if p.parent.name == "Apploader")
with zipfile.ZipFile(apploader_zip) as z:
    item = one(n for n in z.namelist() if n.endswith("swiss/patches/apploader.img"))
    apploader = z.read(item)
if len(apploader) < 32:
    raise ValueError("Invalid apploader")
(sd / "swiss/patches").mkdir(parents=True)
(sd / "swiss/patches/apploader.img").write_bytes(apploader)
(out / "apploader.img").write_bytes(apploader)
license_file = one(p for p in swiss.rglob("LICENSE.txt") if (p.parent / "Licenses").is_dir())
shutil.copy2(license_file, sd / "LICENSE.txt")
shutil.copytree(license_file.parent / "Licenses", sd / "Licenses")

expected = {
    "NES": ["emulators/fceugx/fceugx-gc.dol"],
    "SNES": ["emulators/snes9xgx/snes9xgx-gc.dol"],
    "N64": ["emulators/cube64/cube64-glN64.dol", "emulators/cube64/cube64-glN64-exp.dol",
            "emulators/cube64/cube64-Rice.dol", "emulators/cube64/cube64-Rice-exp.dol",
            "wii64/RiceVideoLinux.ini"],
    "PS1": ["emulators/cubesx/CubeSX-Unai.dol", "emulators/cubesx/CubeSX-Peops.dol"],
}
for system, files in expected.items():
    artifact = root / f"{system}-GameCube-SD"
    for rel in files:
        p = artifact / rel
        if not p.is_file() or p.stat().st_size == 0:
            raise RuntimeError(f"Missing file: {p}")
        if p.suffix.lower() == ".dol":
            check_dol(p)
        dest = sd / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(p, dest)
    archive = root / f"{system}-GameCube-source"
    if not list(archive.rglob("*.tar.gz")):
        raise RuntimeError(f"Missing source archive: {archive}")
    shutil.copytree(archive, source / system)

for system in ("GC", "NES", "SNES", "N64", "PS1", "GB", "GBC", "GBA", "MD", "SMS", "GG"):
    (sd / "games" / system).mkdir(parents=True, exist_ok=True)
for path in ("wii64/saves", "wii64/roms", "snes9xgx/saves", "snes9xgx/cheats", "fceugx/saves", "fceugx/cheats"):
    (sd / path).mkdir(parents=True, exist_ok=True)
shutil.copy2("release/v1.2.md", sd / "README.md")
for path, name in (("tools/n64-emulator/README.md","N64-README.md"), ("tools/nintendo-emulators/README.md","Nintendo-emulators-README.md"), ("tools/ps1-emulator/README.md","PS1-README.md"), ("tools/retroarch-consoles.md","PC-Engine-EXPERIMENTAL.md")):
    shutil.copy2(path, sd / name)
(sd / "BUILD.txt").write_text(revision + "\n")

def make_zip(folder, filename):
    with zipfile.ZipFile(out / filename, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for path in sorted(folder.rglob("*")):
            z.write(path, path.relative_to(folder))
    with zipfile.ZipFile(out / filename) as z:
        if z.testzip() is not None:
            raise RuntimeError(f"Corrupt ZIP: {filename}")

make_zip(sd, "Damar1st-Swiss-v1.2.0-SD.zip")
make_zip(source, "Damar1st-Swiss-v1.2.0-emulator-sources.zip")
print(f"Verified package: {revision}")
