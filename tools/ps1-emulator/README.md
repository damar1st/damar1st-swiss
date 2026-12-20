# PS1 emulator – GameCube return-to-loader test

Builds upstream pcsxgc source at a30b271718541dce8a8fe161b56b90553f66ab7d using libogc2.
Upstream commit replaces the old SDLoad signature check and hardware reboot
with exit(0). Swiss supplies a loader return stub. Actual return and performance
must be tested on GameCube hardware.

Copy the two DOLs from the PS1-GameCube-SD artifact to /emulators/cubesx/.
Try CubeSX-Unai.dol first, with CubeSX-Peops.dol as the alternate renderer.
Keep existing /wiisx/ settings, BIOS and saves. Test via Load ISO and Quit;
default in-game menu combo is Start+X. This workflow does not modify Swiss,
add game images or change the emulator's controller settings.

Source: https://github.com/emukidid/pcsxgc/tree/a30b271718541dce8a8fe161b56b90553f66ab7d

Diagnostic revision: preserves a Swiss STUBHAXX stub detected at main entry, restores it after VM cleanup if changed, and reports the status in the Quit confirmation. If the stub is intact but a reboot still occurs, the underlying SD reload path remains to be diagnosed.
