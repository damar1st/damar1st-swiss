#!/usr/bin/env python3
"""Clean GameCube SD/PS1 shutdown and preserve the Swiss return stub (v4)."""
from pathlib import Path

def replace_once(path, old, new):
    p = Path(path)
    text = p.read_text()
    if text.count(old) != 1:
        raise SystemExit(f"Unexpected upstream code: {path}")
    p.write_text(text.replace(old, new))

replace_once("Gamecube/GamecubeMain.cpp",
    '#include "Autoboot.h"',
    '''#include "Autoboot.h"

#ifdef HW_DOL
// Swiss reserves this low-memory range for its loader stub, below 0x80003000.
static unsigned char savedSwissStub[0x1800] ATTRIBUTE_ALIGN(32);
static bool savedSwissStubValid;
static bool swissStubPresent()
{
    const volatile u32 *signature = (const volatile u32 *)0x80001808;
    return signature[0] == 0x53545542 && signature[1] == 0x48415858;
}

static void restoreSwissStub()
{
    if (!savedSwissStubValid) return;
    void *stub = (void *)0x80001800;
    if (memcmp(stub, savedSwissStub, sizeof(savedSwissStub)) != 0)
        memcpy(stub, savedSwissStub, sizeof(savedSwissStub));
    DCFlushRange(stub, sizeof(savedSwissStub));
    ICInvalidateRange(stub, sizeof(savedSwissStub));
}

const char *swissReturnStatus()
{
    if (!savedSwissStubValid)
        return swissStubPresent() ? "Swiss stub appeared after startup. Quit?" :
                                   "Swiss stub missing at startup and quit. Quit?";
    if (memcmp((const void *)0x80001800, savedSwissStub, sizeof(savedSwissStub)) != 0)
        return "Swiss stub changed; restoring original. Quit?";
    return "Swiss v4: clean return. Quit?";
}
#endif''')
replace_once("Gamecube/GamecubeMain.cpp",
    "int main(int argc, char *argv[]) \n{\n\t/* INITIALIZE */",
    '''int main(int argc, char *argv[]) 
{
#ifdef HW_DOL
    // Register before VM_Init registers its cleanup, so this runs after it.
    savedSwissStubValid = swissStubPresent();
    if (savedSwissStubValid) {
        memcpy(savedSwissStub, (const void *)0x80001800, sizeof(savedSwissStub));
        atexit(restoreSwissStub);
    }
#endif
    /* INITIALIZE */''')
replace_once("Gamecube/menu/MainFrame.cpp",
    '''void Func_ExitToLoader()
{
\tif(menu::MessageBox::getInstance().askMessage("Are you sure you want to exit to loader?"))
\t\tshutdown = 2;
}''',
    '''void Func_ExitToLoader()
{
#ifdef HW_DOL
    extern const char *swissReturnStatus();
    const char *message = swissReturnStatus();
#else
    const char *message = "Are you sure you want to exit to loader?";
#endif
    if(menu::MessageBox::getInstance().askMessage(message))
        shutdown = 2;
}''')

# Cube64 already releases the SD mount and video callback before exit().
# CubeSX used to exit directly from the GUI, skipping its normal cleanup.
# Let libogc2 perform the real STUBHAXX transfer after orderly cleanup.
replace_once("Gamecube/GamecubeMain.cpp",
    '#include "Autoboot.h"',
    '''#include "Autoboot.h"
#ifdef HW_DOL
#include <sdcard/card_cmn.h>
#include <sdcard/card_io.h>
#endif''')

replace_once("Gamecube/GamecubeMain.cpp",
    '// loadISO loads an ISO file as current media to read from.',
    '''#ifdef HW_DOL
void swissCleanReturn()
{
    VIDEO_SetPostRetraceCallback(NULL);
    // Close the active CD image and emulator plugins before unmounting FAT.
    if (hasLoadedISO) {
        SysClose();
        hasLoadedISO = FALSE;
    }
    AESND_Reset();
    fflush(NULL);
    fatUnmount("sd:");

    // A manually mounted "sd:" is not necessarily shut down by fatDeinit().
    // Put initialized SD Gecko/SD2SP2 cards back in the same 512-byte,
    // CRC-disabled state Swiss uses when handing off to another executable.
    for (int channel = 0; channel < MAX_DRIVE; ++channel) {
        if (sdgecko_isInitialized(channel)) {
            sdgecko_setPageSize(channel, 512);
            sdgecko_enableCRC(channel, false);
            sdgecko_doUnmount(channel);
        }
    }

    // Restore now, and again via the existing atexit callback after VM cleanup.
    restoreSwissStub();
    exit(0);
}
#endif

// loadISO loads an ISO file as current media to read from.''')

replace_once("Gamecube/libgui/Gui.cpp",
    'extern char shutdown;',
    '''extern char shutdown;
#ifdef HW_DOL
extern void swissCleanReturn();
#endif''')
replace_once("Gamecube/libgui/Gui.cpp",
    '\t\t\t\texit(0);',
    '''#ifdef HW_DOL
                swissCleanReturn();
#else
                exit(0);
#endif''')


# GameCube autoboot must run after every menu frame and video callback exist.
replace_once("Gamecube/menu/LoadRomFrame.cpp", "#include <unistd.h>", "#include <unistd.h>\n#include <sys/stat.h>\n#include <string.h>")
replace_once("Gamecube/menu/LoadRomFrame.cpp", "LoadRomFrame::LoadRomFrame()\n{\n\t// argv is only setup if we detect argv[0] sd:/ or usb:/\n\t// Yes this happens early, before we've actually run the menu for any frames.\n\tif (Autoboot::hasPath())\n    {\n        const char* path = Autoboot::getPath();\n        //print_gecko(\"Autoboot path: %s\\n\", path);\n\n        fileBrowser_file* autoBoot = (fileBrowser_file*)calloc(1, sizeof(fileBrowser_file));\n        strncpy(autoBoot->name, path, 191);\n\t\tautoBoot->name[191] = '\\0';\n\t\t\n\t\tsetupFatDevice(strncmp(path, \"sd:/\", 4) == 0 ? &topLevel_libfat_Default : &topLevel_libfat_USB);\n        int ret = loadISO(autoBoot);\n\t\tmenu::Gui::getInstance().draw();\t\n\n        if (ret)\n        {\n            menu::MessageBox::getInstance().setMessage(\"Autoboot failed\");\n        }\n        else\n        {\n            Func_SetPlayGame();\n            pMenuContext->setActiveFrame(MenuContext::FRAME_MAIN);\n\t\t\tLoadingBar_showBar(1.0f, \"Loading ...\");\n\t\t\tsleep(3);\n\t\t\tcontrol_info_init(); // by now a Wii remote should've re-sync'd.\n            Func_PlayGame();\n        }\n\t\tAutoboot::setPath(NULL);\n    }", "#ifdef HW_DOL\nvoid AutoStartGameCubePS1()\n{\n    if (!Autoboot::hasPath()) return;\n    const char *path = Autoboot::getPath();\n    if (strncmp(path, \"sd:/\", 4) || strlen(path) >= FILE_BROWSER_MAX_PATH_LEN) {\n        Autoboot::setPath(NULL);\n        menu::MessageBox::getInstance().setMessage(\"Invalid PS1 launch path\");\n        return;\n    }\n    fileBrowser_file disc = {};\n    strcpy(disc.name, path);\n    Autoboot::setPath(NULL);\n\n    setupFatDevice(&topLevel_libfat_Default);\n    struct stat st;\n    if (stat(disc.name, &st) || !S_ISREG(st.st_mode) || !st.st_size) {\n        menu::MessageBox::getInstance().setMessage(\"Swiss PS1 disc not found\");\n        return;\n    }\n    disc.size = st.st_size;\n    if (loadISO(&disc)) {\n        menu::MessageBox::getInstance().setMessage(\"Swiss PS1 autoboot failed\");\n        return;\n    }\n    Func_SetPlayGame();\n    pMenuContext->setActiveFrame(MenuContext::FRAME_MAIN);\n    control_info_init();\n    Func_PlayGame();\n}\n#endif\n\nLoadRomFrame::LoadRomFrame()\n{\n#ifndef HW_DOL\n\t// argv is only setup if we detect argv[0] sd:/ or usb:/\n\t// Yes this happens early, before we've actually run the menu for any frames.\n\tif (Autoboot::hasPath())\n    {\n        const char* path = Autoboot::getPath();\n        //print_gecko(\"Autoboot path: %s\\n\", path);\n\n        fileBrowser_file* autoBoot = (fileBrowser_file*)calloc(1, sizeof(fileBrowser_file));\n        strncpy(autoBoot->name, path, 191);\n\t\tautoBoot->name[191] = '\\0';\n\t\t\n\t\tsetupFatDevice(strncmp(path, \"sd:/\", 4) == 0 ? &topLevel_libfat_Default : &topLevel_libfat_USB);\n        int ret = loadISO(autoBoot);\n\t\tmenu::Gui::getInstance().draw();\t\n\n        if (ret)\n        {\n            menu::MessageBox::getInstance().setMessage(\"Autoboot failed\");\n        }\n        else\n        {\n            Func_SetPlayGame();\n            pMenuContext->setActiveFrame(MenuContext::FRAME_MAIN);\n\t\t\tLoadingBar_showBar(1.0f, \"Loading ...\");\n\t\t\tsleep(3);\n\t\t\tcontrol_info_init(); // by now a Wii remote should've re-sync'd.\n            Func_PlayGame();\n        }\n\t\tAutoboot::setPath(NULL);\n    }\n#endif")
replace_once("Gamecube/GamecubeMain.cpp", "\twhile (menu->isRunning()) {}", "#ifdef HW_DOL\n    extern void AutoStartGameCubePS1();\n    AutoStartGameCubePS1();\n#endif\n\twhile (menu->isRunning()) {}")

# Use the SD adapter Swiss actually selected, rather than a different mounted card.
replace_once("Gamecube/fileBrowser/fileBrowser-libfat.c", "static DISC_INTERFACE* m2loader = &__io_m2ldr;", "static DISC_INTERFACE* m2loader = &__io_m2ldr;\nstatic char swissSdSlot;\nvoid fileBrowser_libfat_setSwissSdSlot(char slot) { swissSdSlot = slot; }")
replace_once("Gamecube/fileBrowser/fileBrowser-libfat.c", "if(f->name[0] == 's') {\n\t\tres = fatMountSimple (\"sd\", m2loader);", "if(f->name[0] == 's') {\n\t\tif (swissSdSlot == 'a' || swissSdSlot == 'b' || swissSdSlot == 'c') {\n\t\t\tres = fatMountSimple(\"sd\", swissSdSlot == 'a' ? get_io_gcsda() :\n\t\t\t                    swissSdSlot == 'b' ? get_io_gcsdb() : get_io_gcsd2());\n\t\t\tif (res) f->deviceName = getDeviceName();\n\t\t\treturn res;\n\t\t}\n\t\tres = fatMountSimple (\"sd\", m2loader);")
replace_once("Gamecube/GamecubeMain.cpp", "    // Register before VM_Init registers its cleanup, so this runs after it.", "    if (argc > 2 && argv[2] && strlen(argv[2]) == 1) {\n        fileBrowser_libfat_setSwissSdSlot(argv[2][0]);\n    }\n    // Register before VM_Init registers its cleanup, so this runs after it.")
replace_once("Gamecube/GamecubeMain.cpp", "#include \"fileBrowser/fileBrowser-libfat.h\"", "#include \"fileBrowser/fileBrowser-libfat.h\"\n#ifdef HW_DOL\nvoid fileBrowser_libfat_setSwissSdSlot(char slot);\n#endif")
replace_once("Gamecube/Autoboot.cpp", "    if (!path) {\n\t\t\tautobootPath = NULL;", "    if (!path) {\n            free(autobootPath);\n\t\t\tautobootPath = NULL;")
