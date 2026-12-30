// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      sn76477_module.h
//      Purpose :   Texas Instruments SN76477 complex sound generator, interface.
//      Date :      30th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

//
//      The real chip is set by resistors, capacitors and voltages on its pins. Here the machine works out what those give,
//      as frequencies and times, and says so. The logic pins are as they are.
//
typedef struct {
    float slfHz;                                                                    // The super low frequency oscillator
    float vcoHz;                                                                    // The VCO, with 0V on its control pin
    float vcoVolts;                                                                 // What is there, if the SLF isn't used
    bool vcoFromSLF;                                                                // The SLF controls the VCO
    float noiseClockHz;                                                             // How often there is a new random bit
    float noiseFilterHz;                                                            // Its filter's 3dB point
    float attackTime,decayTime;                                                     // Seconds, from nothing to all, and back
    float oneShotTime;                                                              // Seconds, negative for ever
    float volume;                                                                   // 0 to 1
    uint8_t mixer;                                                                  // Pins C, B, A as bits 2, 1, 0
    uint8_t envelope;                                                               // Pins 1, 2 as bits 1, 0
    bool inhibit;                                                                   // Silent. The one shot starts when it ends
} SNTPINS;

typedef struct {
    SNTPINS pins;
    float slfPhase,vcoPhase,noisePhase;                                             // 0 to 1 through a cycle. High in the first half
    float noiseLevel;                                                               // On the filter's capacitor, 0 to 1
    bool noiseHigh;                                                                 // and what comes out
    bool vcoAlternate;                                                              // Every second cycle of the VCO
    float oneShotLeft;                                                              // Seconds
    float envelopeLevel;                                                            // On the attack and decay capacitor, 0 to 1
    uint32_t shift;                                                                 // The noise's shift register
} SNT76477;

void SNTReset(SNT76477 *s);
void SNTSetPins(SNT76477 *s,const SNTPINS *pins);
float SNTRun(SNT76477 *s,float seconds);                                            // A short time (20us at most) : its output, -1 to 1
bool SNTIsSilent(const SNT76477 *s);                                                // Nothing is heard until its pins change
