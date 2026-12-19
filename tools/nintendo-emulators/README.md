# NES and SNES launch support for damar1st Swiss

These are separate, minimally modified GameCube homebrew emulator builds. They are not part of Swiss itself. The original source projects and copyrights are retained. The upstream launch code takes a directory and an exact ROM filename; the changes enable that path on GameCube using carda:/, cardb:/ and port2:/.

* Snes9x GX by Daryl Borth and contributors: https://github.com/dborth/snes9xgx/tree/ca61fc6083c7f8a36dacbbe208489a9079dafd15
* FCE Ultra GX by Daryl Borth and contributors: https://github.com/dborth/fceugx/tree/d131c020f7229f1fb174da74ab5beebeb300c077
* libsmb2: https://github.com/dborth/libsmb2/tree/30b3f7b852f530082ad5675c65e7e0401d6db2d9

## Installation

Extract the SD artifact directory contents at the root of the same FAT32 SD card as the new Swiss DOL. Do not copy a Wii DOL or an unmodified GameCube DOL over these patched versions.

```
SD:/
  emulators/snes9xgx/snes9xgx-gc.dol
  emulators/fceugx/fceugx-gc.dol
  games/SNES/
  games/NES/
  snes9xgx/saves/
  fceugx/saves/
```

SNES: .sfc, .smc, .fig, .swc, .bs, .zip. NES: .nes, .fds, .unf, .unif, .nez, .zip. Use a single compatible ROM per ZIP; FDS titles may require their own BIOS. These builds do not contain games or BIOS files.

Keep the working AUTOEXEC.DOL / Swiss setup. Direct launch sets the emulator's Exit to Loader action; verify return-to-Swiss on real hardware. Existing GB and Sega paths are unchanged.

## Build and corresponding source

The separate Nintendo emulators workflow checks out the pinned upstream commit, applies the patch in this directory and runs `make -f Makefile.gc -j3` in the upstream libogc2 container, after building the pinned libsmb2 dependency. The source artifacts include the modified upstream trees and dependency source; do not redistribute only a binary without observing the applicable upstream licenses. No upstream repository is modified.
