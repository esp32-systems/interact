// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      interact_run.c
//      Purpose :   Running the Interact in real time, or faster, and starting a tape.
//      Date :      30th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The next frame is due 16.6ms after the last was. It runs flat out while it starts, for -load and -type, and while the tape
//      turns, unless real speed is chosen for that.
//
//      One that is late is still run, but isn't drawn, though 10 a second always are. If it is very late it starts again from now.
//      Faster than real, only as many are drawn as can be seen. While it is paused (control.py) nothing runs, but for the frames
//      RUN asked for.
//
//      To start a tape it is turned off and on. When the ROM waits for a key L is pressed, and it loads the tape and runs what
//      was on it. Any text to be typed waits until two seconds after the tape has stopped.
//

#include <string.h>
#include "interact_module.h"
#include "storage_module.h"
#include "common_module.h"
#include "sound_module.h"
#include "commit.h"                                                                 // BUILD_COMMIT (made by the build)

#define SEEN_US         (16000)                                                     // Faster than real, one is only drawn this often.
#define ALWAYS_US       (100000)                                                    // However late, one is drawn this often.
#define VERY_LATE       (10)                                                        // Frames
#define TEXT_MAX        (512)
#define SETTLE_FRAMES   (120)                                                       // From the tape stopping to typing
#define GIVE_UP_FRAMES  (600)                                                       // With no tape turning, after L

static int speed = 1;                                                               // Times real speed, 0 for flat out
static bool paused = false,fastTape = true;
static bool isFast = false;                                                         // The frame being run is flat out
static uint32_t framesLeft = 0;                                                     // Paused, but run these first
static bool drawNext = false;                                                       // Whatever else, draw the next
static uint64_t nextTime = 0;                                                       // When the next is due
static uint32_t framesRun = 0,framesDrawn = 0;

static enum { IDLE,PRESS_L,LOADING,SETTLING } boot = IDLE;
static bool bootTape = false,hasTurned = false;
static int bootFrames;
static char bootText[TEXT_MAX];

//
//      Flat out it is silent, as the sound would be too fast.
//
static void _StartAgain(void) {
    SNDMute(paused || speed == 0);
    nextTime = COMClockMicroseconds();
}

void IFCStartClock(void) { _StartAgain(); }

void IFCSetSpeed(int times) {
    speed = (times < 0) ? 0 : (times > IFC_MAX_SPEED) ? IFC_MAX_SPEED : times;
    _StartAgain();
}

void IFCPause(bool on) {
    paused = on;framesLeft = 0;
    _StartAgain();
}

int IFCGetSpeed(void) { return speed; }
bool IFCIsPaused(void) { return paused; }
void IFCSetFastTape(bool on) { fastTape = on; }
bool IFCHasFastTape(void) { return fastTape; }
bool IFCIsFast(void) { return isFast; }

/**
 * @brief      Run some frames, then pause.
 */
void IFCRunFrames(uint32_t frames) { IFCPause(true);framesLeft = frames; }

uint32_t IFCFramesLeft(void) { return framesLeft; }
uint32_t IFCGetFrameCount(void) { return framesRun; }
uint32_t IFCGetFramesDrawn(void) { return framesDrawn; }
void IFCDrawNextFrame(void) { drawNext = true; }
const char *IFCBuildCommit(void) { return BUILD_COMMIT; }

// *******************************************************************************************
//
//                                          Starting
//
// *******************************************************************************************

/**
 * @brief      Turn it off and on, then
 *
 * @param      loadTape  Load the tape that is in, from its start
 * @param      text      Type this (\n, the two characters, as RETURN) : NULL for nothing
 */
void IFCBootStart(bool loadTape,const char *text) {
    int n = 0;
    for (const char *p = text;p != NULL && *p != '\0' && n < TEXT_MAX - 1;p++) {
        if (p[0] == '\\' && p[1] == 'n') { bootText[n++] = '\n';p++; } else bootText[n++] = *p;
    }
    bootText[n] = '\0';
    IFCReset(true);
    if (loadTape) IFCTapeRewind();
    bootTape = loadTape;hasTurned = false;bootFrames = 0;
    boot = PRESS_L;
}

void IFCBootStop(void) { boot = IDLE; }

/**
 * @brief      Each frame, before it is run.
 */
static void _Boot(void) {
    if (boot == IDLE) return;
    bootFrames++;
    switch (boot) {
        case PRESS_L:
            if (!IFCIsWaitingForKey()) return;
            if (bootTape) IFCTypeText((const uint8_t *)"l",1);
            boot = bootTape ? LOADING : SETTLING;bootFrames = bootTape ? 0 : SETTLE_FRAMES;
            break;
        case LOADING:
            if (IFCTapeIsTurning()) { hasTurned = true;bootFrames = 0; }
            else if (hasTurned) { boot = SETTLING;bootFrames = 0; }
            else if (bootFrames > GIVE_UP_FRAMES) boot = IDLE;
            break;
        case SETTLING:
            if (bootText[0] == '\0') { boot = IDLE;break; }
            if (IFCTapeIsTurning()) bootFrames = 0;                                 // (It is loading more.)
            if (bootFrames < SETTLE_FRAMES) break;
            if (!IFCTypeText((const uint8_t *)bootText,strlen(bootText))) LOG("The text can't be typed");
            boot = IDLE;
            break;
        case IDLE: break;
    }
}

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 *
 * @return     true if it did.
 */
bool IFCUpdate(void) {
    static uint64_t lastDrawn = 0;
    if (paused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    const bool turning = IFCTapeIsTurning();
    const bool fast = speed == 0 || boot == PRESS_L || boot == SETTLING || (fastTape && turning); // Chosen, or needed
    if (isFast && !fast) _StartAgain();
    isFast = fast;
    bool draw = true;
    if (!fast) {
        const uint64_t frame = IFC_FRAME_US / speed;
        if (now < nextTime) return false;
        if (now - nextTime > frame * VERY_LATE) _StartAgain();
        else draw = now - nextTime < frame || now - lastDrawn >= ALWAYS_US;
        nextTime += frame;
    }
    if (fast || speed != 1) draw = now - lastDrawn >= SEEN_US;
    if (drawNext) { drawNext = false;draw = true; }
    if (draw) { lastDrawn = now;framesDrawn++; }
    _Boot();
    IFCRunFrame(draw);
    if (turning) STGLoading();                                                      // Flash the LED
    framesRun++;
    if (framesLeft != 0) framesLeft--;
    return true;
}
