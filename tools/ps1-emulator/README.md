# PS1 library – Swiss / GameCube

This package builds the pinned pcsxgc source with Unai and Peops GPU plugins.
The CubeSX V4 SD cleanup and Swiss return stub patch are unchanged; GameCube
autoboot is now deferred until all frames and the controller callback exist.
The actual SD adapter is passed from Swiss. Default in-game menu: START + X.

Install both DOLs in /emulators/cubesx/. Put your own PS1 disc images in
/games/PS1/ (FAT32). Supported launchable formats: CUE/BIN, IMG, ISO,
CHD and PBP. CHD/PBP hardware compatibility still needs testing. For CUE
images, keep referenced tracks next to the sheet with relative references.
Swiss hides referenced BIN/IMG/ISO tracks in the same folder and launches
the CUE. Standalone images remain visible. ZIP is not supported.

Highlight a PS1 title and press Y to choose Auto, Unai or Peops. Auto defaults to Unai for performance; Peops is available for graphics compatibility. Swiss saves your choice per SD-relative disc path in /emulators/cubesx/renderers.ini. If the selected DOL is absent, Swiss tries the other one.
No verified automatic per-game Peops exception database exists yet. Swiss cannot
automatically detect graphical errors or performance after a game boots.
Do not replace an existing renderers.ini when updating.

Keep existing /wiisx/ settings, BIOS and saves, and install the updated Swiss
as both the normal boot DOL and /AUTOEXEC.DOL if both contain Swiss on your SD.
Back up prior DOLs first. Test launch, controls, disc swapping where applicable,
and return from the game with Quit.

Source: https://github.com/emukidid/pcsxgc/tree/a30b271718541dce8a8fe161b56b90553f66ab7d
