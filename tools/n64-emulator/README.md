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
The package contains four patched Cube64 1.4.2 binaries:
- /emulators/cube64/cube64-glN64.dol (4 MiB, alternative graphics)
- /emulators/cube64/cube64-glN64-exp.dol (8 MiB Expansion Pak)
- /emulators/cube64/cube64-Rice.dol (4 MiB, Auto default)
- /emulators/cube64/cube64-Rice-exp.dol (8 MiB Expansion Pak)

Swiss reads the internal cartridge ID, including from ZIP ROMs. Auto prefers
Rice (described as faster for some games in Cube64 1.4.2), with glN64 selected
for Ocarina of Time because of its framebuffer-texture support. This exception
remains provisional on GameCube hardware. Mark an N64 game and press Y to
choose Auto, Rice or glN64. Swiss stores the choice per SD-relative ROM path in
/emulators/cube64/renderers.ini; Auto restores the cartridge-ID rule. Donkey
Kong 64, Majora's Mask, Perfect Dark and StarCraft 64 use the 8 MiB variant;
others use 4 MiB. The manual renderer choice does not change this memory
decision. Install all four DOLs; the selected DOL must exist. Keep /wii64/RiceVideoLinux.ini from the package (back up customized
settings before replacing). All builds share the same native saves and config;
save-state compatibility between variants is not guaranteed.
The 8 MiB build has less GameCube memory available for other emulator caches.
Swiss-launched ROMs start with CPU Clock Divider 3 after loading settings.cfg;
other saved settings are unchanged. The menu can still change the divider
for the current session, and direct DOL launches respect saved settings.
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
