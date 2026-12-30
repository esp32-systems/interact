// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      interact_machine.c
//      Purpose :   The Interact : memory, its devices, reset, the frame.
//      Date :      30th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      $0000-$07FF is the ROM, and $0800-$0FFF was for a second one, which few had. RAM is from $4000, and the first 2464
//      bytes of it are the screen. A real one had 16K at most ; 48K is what the Hector 1, made from it later, had. Between
//      are the devices, each with 2K, so it is taken that they repeat through it (which isn't known) :
//
//          $1000 write     colours 0 and 2, the tape's motor (bit 6) and what is written on it (7)
//          $1800 write     colours 1 and 3, colour 2 half as bright (bit 6), and a bit that is heard (7)
//          $2000, $2800    the sound chip's pins, two bits in each of four addresses
//          $3000 write     its mixer (bits 0-2), and which channel of the A/D converter (3-5)
//          $3000 read      that channel, or for 7 the tape (bit 7) and a counter (0-6)
//          $3800 read      seven rows of the keyboard, then the joysticks
//
//      The counter goes up once for each line of the television : MAME has it as 64us, and the ROM's timings of the tape are
//      in it. So a frame is run a line at a time, and nothing else needs to be counted. The interrupt, rst $38, is at the
//      end of the picture, 60 times a second as the ROM's listing says.
//

#include <string.h>
#include <stdio.h>
#include "interact_module.h"
#include "common_module.h"
#include "cpu_module.h"

#define RAM_START       (0x4000)
#define RAM_SIZE        (0xC000)
#define KYWAIT          (0x07E0)                                                    // In the ROM : wait for a key
#define KYSTAT          (0x5FD0)                                                    // Its variable : not 0 if there is one
#define CHANNEL_TAPE    (7)
#define INTERRUPT_LINE  (IFC_VIDEO_FIRST + IFC_VIDEO_HEIGHT * IFC_ROW_LINES)

static uint8_t rom[IFC_ROM_SIZE];
static uint8_t ram[RAM_SIZE];                                                       // From $4000
static uint32_t ramTop = 0x10000;                                                   // One past the last
static uint8_t latchA = 0,latch3000 = 0;                                            // What was last written to $1000 and $3000
static uint32_t lines = 0;                                                          // Ever : the counter is its low 7 bits
static bool tapeBit = false;
static int overshoot = 0;                                                           // Cycles run past the end of the last line
static bool waitSeen = false;                                                       // KYWAIT has run in this frame
static int framesSinceWait = 1000;

static uint8_t _ReadDevice(uint16_t a) {
    if (a >= 0x3800) return (a & 7) == 7 ? IFCJoystickRead() : IFCKeyboardRead(a & 7);
    if (a < 0x3000) return 0xFF;
    const int channel = (latch3000 >> 3) & 7;
    if (channel != CHANNEL_TAPE) return IFCJoystickAnalogue(channel);
    return (lines & 0x7F) | (tapeBit ? 0x80 : 0);
}

static void _WriteDevice(uint16_t a,uint8_t d) {
    switch (a >> 11) {
        case 2:
            IFCVideoSetA(d);IFCTapeSetMotor((d & 0x40) != 0);
            if ((d ^ latchA) & 0x80) IFCTapeWrite((d & 0x80) != 0);
            latchA = d;
            break;
        case 3: IFCVideoSetB(d);IFCSoundBit((d & 0x80) != 0);break;
        case 4: IFCSoundWrite(a & 3,d);break;
        case 5: IFCSoundWrite(4 + (a & 3),d);break;
        case 6: latch3000 = d;IFCSoundMixer(d & 7);break;
    }
}

static inline uint8_t _Read(uint16_t a) {
    if (a >= RAM_START) return a < ramTop ? ram[a - RAM_START] : 0xFF;
    if (a < IFC_ROM_SIZE) return rom[a];
    return _ReadDevice(a);
}

static inline void _Write(uint16_t a,uint8_t d) {
    if (a >= RAM_START) { if (a < ramTop) ram[a - RAM_START] = d; }
    else _WriteDevice(a,d);
}

static inline uint8_t _Fetch(uint16_t a) {
    if (a == KYWAIT) waitSeen = true;
    return _Read(a);
}

#define CPU_READ8(a)        _Read(a)
#define CPU_FETCH8(a)       _Fetch(a)
#define CPU_WRITE8(a,d)     _Write(a,d)
#define CPU_INTERRUPT_ACK() (CPUSetINT(false),0xFF)                                 // rst $38
#include "cpu_execute.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

uint32_t IFCLines(void) { return lines; }
int IFCLineTime(void) { return _cpuCycles; }

void IFCSetROM(const uint8_t *data) { memcpy(rom,data,sizeof(rom)); }

void IFCInitialise(void) {
    IFCSoundInitialise();
    IFCReset(true);
}

/**
 * @brief      Reset it.
 *
 * @param[in]  clear  Clear the memory, as when it is turned on. The button leaves it, and the ROM then offers R to restart
 */
void IFCReset(bool clear) {
    if (clear) memset(ram,0,sizeof(ram));
    latchA = latch3000 = 0;
    overshoot = 0;framesSinceWait = 1000;waitSeen = false;
    IFCTapeSetMotor(false);
    IFCVideoReset();IFCSoundReset();IFCKeyboardReset();IFCBootStop();
    CPUSetINT(false);CPUReset();
}

int IFCGetMemory(void) { return (ramTop - RAM_START) >> 10; }
void IFCSetMemory(int k) { ramTop = RAM_START + (k == 16 ? 0x4000 : RAM_SIZE); }

uint8_t IFCRead(uint16_t address) { return _Read(address); }
void IFCWrite(uint16_t address,uint8_t data) { _Write(address,data); }
uint8_t IFCPeek(uint16_t address) { return _Read(address); }                        // (No device changes when it is read.)
const uint8_t *IFCGetScreen(void) { return ram; }

bool IFCIsWaitingForKey(void) { return framesSinceWait <= 2; }
bool IFCIsKeyUnread(void) { return ram[KYSTAT - RAM_START] != 0; }

/**
 * @brief      The debugger's fields about the machine.
 */
void IFCGetDebugInfo(int n,char *buffer) {
    if (n == 0) sprintf(buffer,"IO\t%02X %02X",latchA,latch3000);
}

uint64_t ifcTimeCPU = 0,ifcTimeVideo = 0,ifcTimeOther = 0;

/**
 * @brief      Run a frame.
 *
 * @param[in]  draw  false : the picture isn't drawn (the machine is the same)
 */
void IFCRunFrame(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    const uint64_t start = COMClockMicroseconds();
    uint64_t video = 0;
    IFCKeyboardUpdate();IFCJoystickUpdate();
    const uint64_t begin = COMClockMicroseconds();
    for (int line = 0;line < IFC_FRAME_LINES;line++) {
        const int cycles = IFC_LINE_CYCLES - overshoot;
        overshoot = (cycles > 0) ? CPUExecute(cycles) - cycles : -cycles;
        _cpuCycles = 0;
        lines++;
        const bool bit = IFCTapeLine();
        if (bit != tapeBit) { tapeBit = bit;IFCSoundTape(bit); }
        if (line == INTERRUPT_LINE) CPUSetINT(true);
        const int row = line - IFC_VIDEO_FIRST;
        if (draw && row >= 0 && row < IFC_VIDEO_HEIGHT * IFC_ROW_LINES && row % IFC_ROW_LINES == 0) {
            const uint64_t before = COMClockMicroseconds();
            IFCVideoRow(row / IFC_ROW_LINES);
            video += COMClockMicroseconds() - before;
        }
    }
    const uint64_t end = COMClockMicroseconds();
    IFCSoundEndFrame();
    ifcTimeCPU += end - begin - video;ifcTimeVideo += video;
    ifcTimeOther += COMClockMicroseconds() - end + begin - start;
    framesSinceWait = waitSeen ? 0 : framesSinceWait + 1;
    waitSeen = false;
}
