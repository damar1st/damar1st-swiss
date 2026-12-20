# Nintendo 64 and Atari 2600 (experimental)

## N64
Extract the N64-GameCube-SD artifact to the root of the same FAT32 SD card.
Use .z64, .v64, .n64 or .zip ROM files in /games/N64/. ZIP launch from Swiss
supports exactly one N64 ROM per archive (stored or deflated, up to 64 MiB
uncompressed; no encrypted, split or ZIP64 archives). Other files in the ZIP
are ignored. Cube64 extracts to /wii64/.damar1st-rom-cache.tmp on the same SD
card, so allow free space equal to the uncompressed ROM. This reserved cache
file is removed on normal Quit and may be overwritten on the next ZIP launch
if power is interrupted. Original ROMs, ZIPs and saves are not modified.
The package contains two patched Cube64 1.4.2 binaries:\n- /emulators/cube64/cube64-glN64.dol (4 MiB, default)\n- /emulators/cube64/cube64-glN64-exp.dol (8 MiB Expansion Pak)\nSwiss reads the internal cartridge ID, including from ZIP ROMs, and automatically\nselects the 8 MiB build for Donkey Kong 64, Majora's Mask, Perfect Dark and\nStarCraft 64. Other ROMs use the 4 MiB build. Install both DOLs; there is no\nsilent fallback if the selected DOL is missing. Both use the same saves/config.\nThe 8 MiB build has less GameCube memory available for other emulator caches.
The selected ROM and actual SD adapter are passed by Swiss. Save files and
configuration are managed by Cube64 under /wii64/. Actual in-game performance
and return to loader require testing on the target hardware.
Source: https://github.com/emukidid/Wii64/tree/1.4.2

## Atari 2600
Use a recent GameCube RetroArch build with SD2SP2 support and the Stella 2014
core, stella2014_libretro_ngc.dol. Official downloads:
https://buildbot.libretro.com/nightly/nintendo/ngc/
Copy the RetroArch distribution as documented by its upstream package. Swiss
looks for the core at /emulators/retroarch/stella2014_libretro_ngc.dol,
 /retroarch/cores/stella2014_libretro_ngc.dol or
 /retroarch/stella2014_libretro_ngc.dol.
Put .a26, .bin or single-ROM .zip files in /games/A2600/.
Swiss passes the full path to the core. ZIP handling, controller menu, save
behavior and returning to Swiss must be verified on actual hardware.
The core is not included in the Cube64 artifact.
