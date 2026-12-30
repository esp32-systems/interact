// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys that aren't the Interact's.
//      Date :      30th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Print Screen, F12       The menu
//      Ctrl-Escape             Restart : off and on, with the memory cleared
//      Ctrl-Backspace          The reset button, which keeps it
//      Ctrl-F12                Turbo, on or off : as fast as it will go
//
//      The keyboard gives each key here as it goes down. The Interact's keys are read by the
//      machine (interact_keyboard.c), and the joysticks' (interact_joystick.c). Scroll Lock is the debugger's.
//

#include "interact.h"
#include "input.h"
#include "menu.h"
#include "interact_module.h"
#include "usb_keycodes.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define ANY_CTRL        (0x11)                                                      // Modifiers' bits

static volatile bool resetWanted = false,buttonWanted = false,turboWanted = false;

/**
 * @brief      A key has gone down, or up. (This is in the keyboard's handler.)
 */
static void _KeyHandler(uint8_t code,uint8_t modifiers,bool isDown) {
    const bool ctrl = (modifiers & ANY_CTRL) != 0;
    if (!isDown) return;
    #ifdef CPU_DEBUGGER
    if (DBGIsStopped()) { DBGKeyPressed(code);return; }                             // They are the debugger's.
    #endif
    if (ctrl && code == KEY_F12) { turboWanted = true;return; }
    if (MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    DBGKeyPressed(code);
    #endif
    if (ctrl && code == KEY_ESC) resetWanted = true;
    if (ctrl && code == KEY_BACKSPACE) buttonWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyHandler); }

void INPUpdate(void) {
    if (resetWanted) { resetWanted = false;IFCReset(true);IFCKeyboardWait(); }
    if (buttonWanted) { buttonWanted = false;IFCReset(false);IFCKeyboardWait(); }
    if (turboWanted) { turboWanted = false;IFCSetSpeed(IFCGetSpeed() == 0 ? 1 : 0); }
}
