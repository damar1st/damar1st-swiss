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
