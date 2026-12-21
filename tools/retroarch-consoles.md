# Neo Geo and PC Engine (experimental GameCube integration)

Starting with the build following r2259, Swiss recognizes /games/NeoGeo/
and /games/PCE/ (including the display-name aliases Neo Geo and PC Engine).
No changes to the previously installed emulators are required.

## Installation
Obtain the GameCube (ngc) DOLs from the official Libretro buildbot:
- https://buildbot.libretro.com/nightly/nintendo/ngc/latest/fbalpha2012_neogeo_libretro_ngc.dol.zip
- https://buildbot.libretro.com/nightly/nintendo/ngc/latest/mednafen_pce_fast_libretro_ngc.dol.zip

Extract the DOLs (not the ZIP archives) into /emulators/retroarch/ on the
same SD card. Swiss also recognizes /retroarch/cores/ and /retroarch/.
The cores are external installations, not included in Swiss.
Install the RetroArch distribution as documented upstream if needed.

## Neo Geo
Put ZIP ROM sets using their original arcade short names into /games/NeoGeo/.
Do not unzip or rename individual game ZIPs. The matching FB Alpha 2012
Neo Geo set (v0.2.97.29 according to upstream core info), parent sets if
needed, and your own neogeo.zip BIOS belong in the same game directory.
Swiss hides neogeo.zip from the selection list.
Large ROM sets may exceed GameCube memory; start with smaller titles.
This core is explicitly non-commercial: do not bundle it with consoles sold
commercially or otherwise use it outside the upstream license.
See https://docs.libretro.com/library/fbalpha2012_neogeo/ and
https://github.com/libretro/libretro-core-info/blob/master/fbalpha2012_neogeo_libretro.info.

## PC Engine
Put .pce files and ZIPs containing a single HuCard ROM in /games/PCE/.
CD content may use .cue (with its original track files), .ccd (with its
matching image and subchannel files), or .chd. Companion files are not
listed as separate games. CD support is experimental on GameCube. For CD
games, place your own syscard3.pce BIOS in RetroArch's system directory
(default /retroarch/system/). HuCard games do not need a CD BIOS.
See https://docs.libretro.com/library/beetle_pce_fast/.

## Test
Select a game in Swiss and press A. Swiss passes its full external SD content path as a single positional argument
to the GameCube RetroArch frontend (including spaces and the original basename).
The cores handle controller mapping, saves and quitting. Configure the
RetroArch menu-toggle hotkey if necessary. Direct launch, actual performance,
controller input, save handling, and return to Swiss need real-hardware tests.
No game ROMs or BIOS are included.
