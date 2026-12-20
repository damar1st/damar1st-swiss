# Nintendo 64 and Atari 2600 (experimental)

## N64
Extract the N64-GameCube-SD artifact to the root of the same FAT32 SD card.
Use uncompressed .z64, .v64 or .n64 ROM files in /games/N64/.
The patched Cube64 1.5.0 binary is at /emulators/cube64/cube64-glN64.dol.
The selected ROM and actual SD adapter are passed by Swiss. Save files and
configuration are managed by Cube64 under /wii64/. Actual in-game performance
and return to loader require testing on the target hardware.
Source: https://github.com/emukidid/Wii64/tree/a96d9758a1d15a72577a5546c66068f627ea21bd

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
