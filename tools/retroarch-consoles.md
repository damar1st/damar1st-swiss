# PC Engine (optional experimental GameCube integration)

Swiss recognizes /games/PCE/ (including PC Engine and TurboGrafx aliases).
This integration is NOT hardware-validated and the core is not distributed with V1.2.
Install the GameCube (ngc) Beetle PCE Fast DOL separately from the official Libretro buildbot:
https://buildbot.libretro.com/nightly/nintendo/ngc/latest/mednafen_pce_fast_libretro_ngc.dol.zip
Extract the DOL to /emulators/retroarch/; Swiss also recognizes /retroarch/cores/ and /retroarch/.
Put .pce files and ZIPs containing a single HuCard ROM in /games/PCE/.
CD content may use .cue with its tracks, .ccd with its image/subchannel files, or .chd.
CD support is experimental and may require your own syscard3.pce BIOS in /retroarch/system/.
See https://docs.libretro.com/library/beetle_pce_fast/.
Direct launch and return to Swiss need real-hardware testing. Configure the RetroArch menu-toggle hotkey in the emulator.
