// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      interact_sound.c
//      Purpose :   The Interact's sound : what its SN76477 is wired to, and the bit that a program makes a noise with.
//      Date :      30th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The chip's pins are set by bits 7 and 6 of eight addresses, and three bits of $3000 for its mixer. Each switches a resistor or a
//      capacitor in or out. Those are the same on a Hector, where MAME's authors measured what they do, so the frequencies
//      here are from there. What each bit does :
//
//                  bit 7                                   bit 6
//          $2000   a bigger capacitor for the envelope     a slower attack
//          $2001   the SLF slower                          the SLF slower still
//          $2002   the VCO lower                           the VCO lower still
//          $2003   more filtering of the noise             a slower decay
//          $2800   more filtering of the noise             the SLF controls the VCO
//          $2801   not as loud                             the one shot has finished
//          $2802   envelope, pin 1                         inhibit : silent
//          $2803   envelope, pin 2                         volts on the VCO's pin : much lower
//
//      Sound is made as the machine runs : a change first makes the samples up to when it happened, so what a program does with
//      its own bit is right to the cycle. The sound task (core 1, on the board) takes them from a queue. The chip is worked out
//      every 16 cycles, and each sample is the average over its time. While it runs flat out none are made.
//

#include <string.h>
#include <stdio.h>
#include "interact_module.h"
#include "common_module.h"
#include "sound_module.h"
#include "sn76477_module.h"

#define QUEUE_SIZE      (8192)                                                      // Samples, a power of 2
#define SOME            (1024)                                                      // Waited for, after it has run out
#define STEP            (16)                                                        // Cycles
#define STEP_SECONDS    ((float)STEP / IFC_CLOCK)
#define CHIP_LEVEL      (9000)
#define BIT_LEVEL       (6000)
#define TAPE_LEVEL      (1500)
#define MIXER_TAPE      (7)                                                         // The chip is silent, and the tape is heard
#define NOISE_CLOCK     (24900.0f)                                                  // From 47K

static SNT76477 chip;
static uint8_t latches[8];
static uint8_t mixer = 0;
static bool bit = false,tape = false;
static int64_t heardTo = 0;                                                         // Cycles, ever
static int16_t queue[QUEUE_SIZE];
static uint32_t added = 0,taken = 0;                                                // Ever
static int rate = 48000;
static float sum = 0;                                                               // Of the sample being made : level x time,
static int64_t timeIn = 0;                                                          // and its time so far, cycles x the rate
static float centre = 0;                                                            // What it is centred on, slowly

#define HIGH7(n)        ((latches[n] >> 7) & 1)
#define HIGH6(n)        ((latches[n] >> 6) & 1)

// *******************************************************************************************
//
//                                      What the pins do
//
// *******************************************************************************************

static void _SetPins(void) {
    static const float slf[2][2] = { { 255.0f,65.0f },{ 17.0f,4.3f } };             // [capacitor][resistor], measured on a Hector
    static const float vco[2][2] = { { 5100.0f,1200.0f },{ 570.0f,120.0f } };
    static const float capacitor[2] = { 0.47e-6f,1.47e-6f };                        // The envelope's
    static const float attack[2] = { 32054.0f,180000.0f },decay[2] = { 252325.0f,680000.0f };
    static const float filterR[2] = { 76000.0f,330000.0f },filterC[2] = { 390e-12f,8600e-12f };
    SNTPINS p;
    p.slfHz = slf[HIGH7(1)][HIGH6(1)];
    p.vcoFromSLF = HIGH6(4);
    p.vcoHz = vco[HIGH7(2)][HIGH6(2)] * (p.vcoFromSLF ? 12.0f : 1.0f);              // (Another resistor goes in with it.)
    p.vcoVolts = HIGH6(7) ? 1.41f : 0;
    p.noiseClockHz = NOISE_CLOCK;
    p.noiseFilterHz = 1.28f / (filterR[HIGH7(4)] * filterC[HIGH7(3)]);
    p.attackTime = attack[HIGH6(0)] * capacitor[HIGH7(0)];
    p.decayTime = decay[HIGH6(3)] * capacitor[HIGH7(0)];
    p.oneShotTime = HIGH6(5) ? 0 : -1;
    p.volume = HIGH7(5) ? 0.5f : 1.0f;
    p.mixer = ((mixer & 2) << 1) | ((mixer & 1) << 1) | ((mixer >> 2) & 1);         // Bit 2 is A, 0 is B, 1 is C
    p.envelope = (HIGH7(6) << 1) | HIGH7(7);
    p.inhibit = HIGH6(6);
    SNTSetPins(&chip,&p);
}

// *******************************************************************************************
//
//                                        Making samples
//
// *******************************************************************************************

static void KEEPINRAM(_AddSample)(float level) {
    centre += (level - centre) * 0.0005f;
    float out = level - centre;
    if (out > 32767.0f) out = 32767.0f;
    if (out < -32768.0f) out = -32768.0f;
    if (added - __atomic_load_n(&taken,__ATOMIC_ACQUIRE) >= QUEUE_SIZE) return;     // (Full, when faster than real : dropped)
    queue[added % QUEUE_SIZE] = (int16_t)out;
    __atomic_store_n(&added,added + 1,__ATOMIC_RELEASE);
}

/**
 * @brief      The same level, for some cycles.
 */
static void KEEPINRAM(_Hold)(float level,int cycles) {
    int64_t left = (int64_t)cycles * rate;                                          // Scaled : a sample is a second's cycles
    while (left > 0) {
        const int64_t part = (left < IFC_CLOCK - timeIn) ? left : IFC_CLOCK - timeIn;
        sum += level * (float)part;
        timeIn += part;left -= part;
        if (timeIn < IFC_CLOCK) break;
        _AddSample(sum / IFC_CLOCK);
        sum = 0;timeIn = 0;
    }
}

/**
 * @brief      Make the samples up to now.
 */
static void KEEPINRAM(_HearUntilNow)(void) {
    const int64_t now = (int64_t)IFCLines() * IFC_LINE_CYCLES + IFCLineTime();
    if (IFCIsFast()) { heardTo = now;return; }
    const float other = (bit ? BIT_LEVEL : 0) + ((tape && mixer == MIXER_TAPE && !HIGH6(6)) ? TAPE_LEVEL : 0);
    while (heardTo < now) {
        const int cycles = (now - heardTo < STEP) ? (int)(now - heardTo) : STEP;
        _Hold(other + CHIP_LEVEL * SNTRun(&chip,cycles * (STEP_SECONDS / STEP)),cycles);
        heardTo += cycles;
    }
}

// *******************************************************************************************
//
//                                      The machine's side
//
// *******************************************************************************************

void IFCSoundWrite(int n,uint8_t data) {
    if (((data ^ latches[n]) & 0xC0) == 0) return;
    _HearUntilNow();
    latches[n] = data;
    _SetPins();
}

void IFCSoundMixer(uint8_t data) {
    if (data == mixer) return;
    _HearUntilNow();
    mixer = data;
    _SetPins();
}

void IFCSoundBit(bool on) { if (on != bit) { _HearUntilNow();bit = on; } }
void IFCSoundTape(bool on) { if (on != tape) { _HearUntilNow();tape = on; } }
void IFCSoundEndFrame(void) { _HearUntilNow(); }

void IFCSoundReset(void) {
    memset(latches,0,sizeof(latches));
    latches[6] = 0x40;                                                              // Inhibited (the ROM does this first)
    mixer = 0;bit = tape = false;
    SNTReset(&chip);_SetPins();
}

/**
 * @brief      What it is doing : the latches, the mixer, and what the chip has been given.
 */
void IFCSoundState(char *buffer,int size) {
    const SNTPINS *p = &chip.pins;
    int n = 0;
    for (int i = 0;i < 8;i++) n += snprintf(buffer + n,size - n,"%d ",latches[i] >> 6);
    snprintf(buffer + n,size - n,"%d %d %d %d %d %d %d %d",mixer,p->mixer,p->envelope,p->inhibit,(int)(p->slfHz * 10),
             (int)(p->vcoHz * 0.02f / (p->vcoVolts + 0.02f)),p->vcoFromSLF,(int)(chip.envelopeLevel * 100));
}

/**
 * @brief      The sound task's side. If there aren't enough the last goes on, and it waits for some, so that it isn't always
 *             running out.
 */
static void _Fill(int16_t *stereo,int frames) {
    static int16_t last = 0;
    static bool isWaiting = true;
    uint32_t ready = __atomic_load_n(&added,__ATOMIC_ACQUIRE) - taken;
    if (isWaiting && ready >= (uint32_t)frames + SOME) isWaiting = false;
    for (int i = 0;i < frames;i++) {
        if (!isWaiting && ready == 0) isWaiting = true;
        if (!isWaiting) {
            last = queue[taken % QUEUE_SIZE];
            __atomic_store_n(&taken,taken + 1,__ATOMIC_RELEASE);
            ready--;
        }
        stereo[i * 2] = stereo[i * 2 + 1] = last;
    }
}

void IFCSoundInitialise(void) {
    if (SNDGetSampleFrequency() > 0) rate = SNDGetSampleFrequency();
    IFCSoundReset();
    SNDSetSource(_Fill);
}
