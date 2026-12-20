#!/usr/bin/env python3
"""GameCube-only direct ROM loading for pinned Wii64 1.4.2 source."""
from pathlib import Path
import json

EDITS = json.loads("{\"fileBrowser/fileBrowser-libfat.c\":[[\"static int mounted[5];\",\"static int mounted[5];\\n#ifdef HW_DOL\\n// Swiss passes the actual SD adapter; avoid silently picking another card.\\nstatic char swissSdSlot;\\nvoid fileBrowser_libfat_setSwissSdSlot(char slot) { swissSdSlot = slot; }\\n#endif\"],[\"\\tif(mounted[2]) return 1;\\n\\tres = fatMountSimple (\\\"sd\\\", sd2sp2);\",\"\\tif(mounted[2]) return 1;\\n#ifdef HW_DOL\\n\\tif (swissSdSlot == 'a' || swissSdSlot == 'b' || swissSdSlot == 'c') {\\n\\t\\tres = fatMountSimple(\\\"sd\\\", swissSdSlot == 'a' ? carda :\\n\\t\\t                          swissSdSlot == 'b' ? cardb : sd2sp2);\\n\\t\\tif (res) mounted[2] = 1;\\n\\t\\treturn res;\\n\\t}\\n#endif\\n\\tres = fatMountSimple (\\\"sd\\\", sd2sp2);\"],[\"\\t\\tfd = fopen( file->name, \\\"rb\\\");\\n\\t\\tstruct stat fileInfo;\",\"\\t\\tfd = fopen( file->name, \\\"rb\\\");\\n\\t\\tif (!fd) return FILE_BROWSER_ERROR;\\n\\t\\tstruct stat fileInfo;\"]],\"menu/LoadRomFrame.cpp\":[[\"#include <unistd.h>\",\"#include <unistd.h>\\n#include <sys/stat.h>\\n#include <stdio.h>\\n#include <stdlib.h>\\n#include <string.h>\"],[\"LoadRomFrame::LoadRomFrame()\",\"#ifdef HW_DOL\\n// Run only after all menu frames and the video callback are initialized.\\nvoid AutoStartGameCubeRom(const char *path)\\n{\\n\\tif (!path || strncmp(path, \\\"sd:/\\\", 4) || strlen(path) >= FILE_BROWSER_MAX_PATH_LEN)\\n\\t\\treturn;\\n\\tsetupFatDevice(&topLevel_libfat_Default);\\n\\tstruct stat st;\\n\\tif (stat(path, &st) || !S_ISREG(st.st_mode) || st.st_size < 64) {\\n\\t\\tmenu::MessageBox::getInstance().setMessage(\\\"Swiss ROM not found\\\");\\n\\t\\treturn;\\n\\t}\\n\\tfileBrowser_file *rom = (fileBrowser_file*)calloc(1, sizeof(*rom));\\n\\tif (!rom) return;\\n\\tstrcpy(rom->name, path);\\n\\trom->size = st.st_size;\\n\\t// ROM cache retains this file object while the game is loaded.\\n\\tif (loadROM(rom)) {\\n\\t\\tmenu::MessageBox::getInstance().setMessage(\\\"Swiss autoboot failed\\\");\\n\\t\\treturn;\\n\\t}\\n\\tFunc_SetPlayGame();\\n\\tpMenuContext->setActiveFrame(MenuContext::FRAME_MAIN);\\n\\tcontrol_info_init();\\n\\tFunc_PlayGame();\\n}\\n#endif\\n\\nLoadRomFrame::LoadRomFrame()\"]],\"main/main_gc-menu2.cpp\":[[\"#include <malloc.h>\",\"#include <malloc.h>\\n#include <string.h>\"],[\"#else\\n\\tload_config(\\\"sd\\\");\\n#endif\",\"#else\\n#ifdef HW_DOL\\n\\tif (argc > 2 && argv[2] && strlen(argv[2]) == 1) {\\n\\t\\tfileBrowser_libfat_setSwissSdSlot(argv[2][0]);\\n\\t}\\n#endif\\n\\tload_config(\\\"sd\\\");\\n#endif\"],[\"\\twhile (menu->isRunning()) {}\",\"#ifdef HW_DOL\\n\\tif (argc > 1 && argv[1] && !strncmp(argv[1], \\\"sd:/\\\", 4)) {\\n\\t\\textern void AutoStartGameCubeRom(const char *);\\n\\t\\tAutoStartGameCubeRom(argv[1]);\\n\\t}\\n#endif\\n\\twhile (menu->isRunning()) {}\"],[\"#include \\\"../fileBrowser/fileBrowser-libfat.h\\\"\",\"#include \\\"../fileBrowser/fileBrowser-libfat.h\\\"\\n#ifdef HW_DOL\\nvoid fileBrowser_libfat_setSwissSdSlot(char slot);\\n#endif\"]]}")
# Both the mini and advanced menus set shutdown=2 and reach Gui::draw().
# Swiss installs a STUBHAXX return stub; libogc2's exit() checks it and
# shuts down the system before transferring control (or hot-resets if absent).
# The old raw PSO jump bypasses that cleanup, including VM_Init's atexit hook.
EDITS["libgui/Gui.cpp"] = [
    ('#include "../main/wii64config.h"', '''#include "../main/wii64config.h"
#ifdef HW_DOL
#include <stdlib.h>
#include <fat.h>
extern "C" {
#include "../fileBrowser/fileBrowser.h"
#include "../fileBrowser/fileBrowser-libfat.h"
}
#endif'''),
    ('''#ifdef WII
				exit(0);
#endif
				void (*rld)() = (void (*)()) 0x80001800;
				rld();''', '''#ifdef HW_DOL
				// The game has already returned to the menu and autosaved.
				VIDEO_SetPostRetraceCallback(NULL);
				fileBrowser_libfat_deinit(&topLevel_libfat_Default);
				fatUnmount("sd:");
				exit(0);
#else
#ifdef WII
				exit(0);
#endif
				void (*rld)() = (void (*)()) 0x80001800;
				rld();
#endif'''),
]

# Keep ZIP support in the GameCube auto-launch path. The file remains on SD
# while Cube64's ROM cache may need to stream blocks from it.
EDITS["menu/LoadRomFrame.cpp"] += [
    ('''#ifdef HW_DOL
// Run only after all menu frames and the video callback are initialized.''', '''#ifdef HW_DOL
#include "SwissZip.h"
static const char swissZipCache[] = "sd:/wii64/.damar1st-rom-cache.tmp";
static bool swissZipActive;

void RemoveSwissZipCache()
{
	if (swissZipActive) {
		remove(swissZipCache);
		swissZipActive = false;
	}
}

static void SwissZipProgress(float progress)
{
	LoadingBar_showBar(progress, "Extracting N64 ZIP to SD");
}

// Run only after all menu frames and the video callback are initialized.'''),
    ('''	fileBrowser_file *rom = (fileBrowser_file*)calloc(1, sizeof(*rom));
	if (!rom) return;''', '''	const char *extension = strrchr(path, '.');
	if (extension && !strcasecmp(extension, ".zip")) {
		mkdir("sd:/wii64", 0777);
		const char *error = SwissZip::unpack(path, swissZipCache, SwissZipProgress);
		if (error) {
			menu::MessageBox::getInstance().setMessage(error);
			return;
		}
		swissZipActive = true;
		path = swissZipCache;
		if (stat(path, &st) || !S_ISREG(st.st_mode)) {
			RemoveSwissZipCache();
			menu::MessageBox::getInstance().setMessage("Cannot read N64 ZIP cache");
			return;
		}
	}
	fileBrowser_file *rom = (fileBrowser_file*)calloc(1, sizeof(*rom));
	if (!rom) {
		RemoveSwissZipCache();
		return;
	}'''),
    ('''	if (loadROM(rom)) {
		menu::MessageBox::getInstance().setMessage("Swiss autoboot failed");''', '''	if (loadROM(rom)) {
		if (swissZipActive) {
			fileBrowser_libfat_deinit(&topLevel_libfat_Default);
			RemoveSwissZipCache();
		}
		menu::MessageBox::getInstance().setMessage("Swiss autoboot failed");'''),
]
EDITS["libgui/Gui.cpp"] += [
    ('#include <fat.h>', '#include <fat.h>\nextern void RemoveSwissZipCache();'),
    ('''				fileBrowser_libfat_deinit(&topLevel_libfat_Default);
				fatUnmount("sd:");''', '''				fileBrowser_libfat_deinit(&topLevel_libfat_Default);
				RemoveSwissZipCache();
				fatUnmount("sd:");'''),
]

# A saved settings.cfg may override the upstream GameCube default of 3.
# Swiss launches use a consistent baseline in all four variants; direct DOL
# launches still respect the saved setting, and the menu remains adjustable.
EDITS["main/main_gc-menu2.cpp"] += [
    ('''\tMenuContext *menu = new MenuContext(vmode);''', '''#ifdef HW_DOL
\tif (argc > 1 && argv[1] && !strncmp(argv[1], "sd:/", 4)) {
\t\tcount_per_op = COUNT_PER_OP_3;
\t}
#endif
\tMenuContext *menu = new MenuContext(vmode);'''),
]

for filename, replacements in EDITS.items():
    path = Path(filename)
    data = path.read_bytes()
    crlf = b"\r\n" in data
    text = data.decode("utf-8").replace("\r\n", "\n")
    for before, after in replacements:
        if text.count(before) != 1:
            raise SystemExit(f"Unexpected source in {filename}: {before[:80]}")
        text = text.replace(before, after, 1)
    if crlf:
        text = text.replace("\n", "\r\n")
    path.write_bytes(text.encode("utf-8"))

# Copy the standalone streaming ZIP reader into the upstream build tree.
Path("menu/SwissZip.h").write_bytes(Path(__file__).with_name("SwissZip.h").read_bytes())
