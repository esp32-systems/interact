// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Interact Family Computer emulator
//      Date :      30th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Runs the Interact in real time, a frame (a 60th of a second) at a time. Scroll Lock stops it, in the
//      debugger (the runtime's -debug starts it stopped), and Print Screen opens the menu. In the runtime
//      the options in help.txt can be given.
//

#include "interact.h"
#include "cpu_module.h"
#include "interact_module.h"
#include "storage_module.h"
#include "input.h"
#include "menu.h"
#include "roms_module.h"
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

static ROMFILE romFiles[] = {                                                       // In /systems/roms/interact
    { "interact.rom",IFC_ROM_SIZE,NULL },
    { NULL,0,NULL }
};

static const char *tapeOption = NULL,*typeOption = NULL,*screenshot = NULL,*dumpFile = NULL;
static int framesOption = 0,speedOption = -1;

/**
 * @brief      Read the command line (the runtime's ; the board has none), over the settings.
 */
static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-realtape") == 0) IFCSetFastTape(false);
        if (value == NULL) continue;
        if (strcmp(option,"-tape") == 0 && !IFCTapeInsert(strcmp(value,"-") == 0 ? "" : value)) LOG("No tape %s",value);
        if (strcmp(option,"-load") == 0) tapeOption = value;
        if (strcmp(option,"-memory") == 0) IFCSetMemory(atoi(value));
        if (strcmp(option,"-type") == 0) typeOption = value;
        if (strcmp(option,"-speed") == 0) speedOption = (strcasecmp(value,"max") == 0) ? 0 : atoi(value);
        if (strcmp(option,"-frames") == 0) framesOption = atoi(value);
        if (strcmp(option,"-screenshot") == 0) screenshot = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
    }
}

/**
 * @brief      Save the display, for -screenshot : a PPM file, red, green and blue bytes (the
 *             frame buffer is blue, green, red).
 *
 * @return     false if it can't be.
 */
static bool _SavePicture(void) {
    FILE *f = fopen(screenshot,"wb");
    if (f == NULL) { LOG("Can't write %s",screenshot);return false; }
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

/**
 * @brief      Save memory, for -dump : $4000-$FFFF, and a line of text about the rest.
 *
 * @return     false if it can't be.
 */
static bool _SaveMemory(void) {
    char sound[160];
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    for (int a = 0x4000;a < 0x10000;a++) fputc(IFCPeek(a),f);
    IFCSoundState(sound,sizeof(sound));
    fprintf(f,"%02X%02X %02X%02X %02X%02X %02X%02X %04X %04X %d sound %s tape %d\n",cpu8080.a,cpu8080.f,cpu8080.b,cpu8080.c,
            cpu8080.d,cpu8080.e,cpu8080.h,cpu8080.l,cpu8080.sp,cpu8080.pc,cpu8080.iff,sound,IFCTapePosition());
    return fclose(f) == 0;
}

/**
 * @brief      Get its ROM, from the storage : it waits until it is there.
 *
 * @return     false if it never will be, or it is being closed.
 */
static bool _LoadROMs(void) {
    CTLSetWaiting(true);
    if (!ROMLoad("interact",romFiles,CTLUpdate)) return false;
    CTLSetWaiting(false);
    return true;
}

#ifdef CPU_DEBUGGER
static void _Restart(void) { IFCReset(true); }
#endif

/**
 * @brief      Run the Interact.
 *
 * @return     Never returns on the board.
 */
int MAINPROGRAM(void) {
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    STGInitialise();
    if (!_LoadROMs()) return 1;
    static const CTLMENU menu = { MEN_ROWS,MEN_COLUMNS,MENIsOpen,MENGetSelected,MENGetText };
    CTLSetMenu(&menu);INPInitialise();
    IFCSetROM(romFiles[0].data);ROMFree(&romFiles[0]);
    SETLoad();
    _Options();
    IFCInitialise();
    if (speedOption >= 0) IFCSetSpeed(speedOption);
    if (tapeOption != NULL && !IFCTapeInsert(tapeOption)) LOG("No tape %s",tapeOption);
    if (tapeOption != NULL || typeOption != NULL) IFCBootStart(tapeOption != NULL,typeOption);
    #ifdef CPU_DEBUGGER
    DBGSetMachine(IFCPeek,IFCGetDebugInfo,_Restart);
    DBGSetIdle(CTLUpdate);                                                          // Commands work in the debugger too.
    #endif
    LOG("Interact Family Computer : Print Screen the menu, Scroll Lock the debugger");
    IFCStartClock();
    while (COMAppRunning()) {
        CTLUpdate();                                                                // Commands from control.py
        if (MENUpdate()) { COMUpdate();continue; }                                  // It is open : the Interact is stopped
        INPUpdate();
        const int next = IFCGetFrameCount() + 1;
        if (framesOption > 0 && next >= framesOption) IFCDrawNextFrame();
        const bool frame = IFCUpdate();
        if (frame && framesOption > 0 && next >= framesOption) break;
        COMUpdate();
    }
    if (screenshot != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
