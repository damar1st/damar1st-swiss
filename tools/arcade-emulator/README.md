# Arcade support (GameCube)

Put your existing lawfully obtained arcade ROM sets, unchanged, in `/games/Arcade/`. The former `/games/NeoGeo/` folder and aliases remain supported under the Arcade display name. Keep the matching `neogeo.zip` BIOS next to Neo Geo games; Swiss hides it as a support file. Do not unpack or rename a ROM ZIP. The catalogue identifies sets by their standard short basename; it does not verify game CRCs or guarantee hardware compatibility.

Copy the matching DOLs to `/emulators/retroarch/`; the existing alternative locations `/retroarch/cores/` and `/retroarch/` are supported too.
- fbalpha2012_cps1_libretro_ngc.dol – CPS1 (e.g. 1941)
- fbalpha2012_cps2_libretro_ngc.dol – CPS2 (e.g. 1944)
- fbalpha2012_neogeo_libretro_ngc.dol – Neo Geo (e.g. mslug)
- fbalpha2012_libretro_ngc.dol – other supported arcade hardware in the GX build
- mednafen_pce_fast_libretro_ngc.dol – PC Engine (unchanged library)

The GameCube-specific full FB Alpha build excludes the dedicated CPS and Neo Geo families, so do not substitute it for the dedicated cores. The GameCube has limited RAM and larger sets will not necessarily run. Unknown or upstream-excluded sets are not guessed or launched.

Copy the supplied `emulators/retroarch/arcade.tsv` from the Swiss artifact to the SD card. This external catalogue is loaded once on the main thread only when entering the Arcade library (or launching an arcade ROM). Titles and routing are then looked up in RAM with a binary search. No archive extraction, game images or internet access is required on the console. Upstream gamelist table descriptions can have truncated suffixes.

## Sources
The factual ROM short IDs, title metadata and status were derived from the following pinned game lists:
- https://github.com/libretro/fbalpha2012/blob/0ce31536bef3162fe7e69ff5f555334ec4913cef/svn-current/trunk/gamelist-gx.txt
- https://github.com/libretro/fbalpha2012_neogeo/blob/e092097037d494c50d17c5144a2758d68538061b/gamelist.txt
- https://github.com/libretro/fbalpha2012_cps1/blob/5542c1848ef81e92db311193b01dc349bc29d7cc/gamelist.txt
- https://github.com/libretro/fbalpha2012_cps2/blob/e3f3ae46f120228b74d41e2b2862f1fbf1d7eb5b/gamelist.txt

Run `python3 tools/arcade-emulator/generate-catalog.py` from the repository to regenerate metadata from those lists. This script requires Internet access; the compiled Swiss does not.

## Test cores
The separate RetroArch core workflow builds the pinned native GameCube frontend with explicit single-content-argument handling, a verified inline command-line reserve transferred together with the DOL, support for both loader-stub signature offsets, early preservation/restoration of the loader stub, and storage cleanup. Test the direct boot and Quit separately on real hardware. The corresponding source is uploaded alongside each binary.


## Single-use Arcade launch request

The Swiss Arcade launcher writes a per-core request under `/emulators/retroarch/`, named `<core>_libretro_ngc.dol.launch`. The updated matching core reads it only once after mounting SD volumes, verifies the core name and SD path, removes the request before opening the ROM, and feeds the full ZIP path directly to RetroArch. The launch is refused if the request cannot be removed, the ROM cannot be read, or more than one mounted card supplies a request for the same core. The core also records a small diagnostic in `<core>_libretro_ngc.dol.launch.log`, including the requested path, argument forwarding, ROM readability, core load result and driver initialization. This does not change the user's RetroArch logging settings. Only Arcade uses this new protocol; PC Engine retains its existing launch path.

Update Swiss and the matching Arcade DOL together. An older core cannot consume the request. If power is cut before the core reads a pending file, remove the leftover `.launch` file before manually starting that core; launching a new game through Swiss replaces the pending request for the same core. No ROM file is renamed, extracted or modified.

Test the request parser on a POSIX host: `cc -std=c99 -Wall -Wextra -Werror tools/arcade-emulator/test-launch-request.c -o /tmp/test-launch-request && /tmp/test-launch-request`. The fixtures are synthetic and contain no game data.

FB Alpha 2012 is **non-commercially licensed**. These test builds are for personal use; do not bundle them with commercial consoles or sell them. No ROMs or BIOS images are included. RetroArch and the respective core source/license files are included in the separate source archive.
