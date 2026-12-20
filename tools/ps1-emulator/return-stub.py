#!/usr/bin/env python3
"""Preserve a verified Swiss low-memory return stub; report startup/quit status."""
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
    if (memcmp(stub, savedSwissStub, sizeof(savedSwissStub)) == 0) return;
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
    return "Swiss stub intact. Quit?";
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
