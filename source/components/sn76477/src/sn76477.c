// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      sn76477.c
//      Purpose :   Texas Instruments SN76477 complex sound generator.
//      Date :      30th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      From the data sheet. The SLF is a triangle, and a square wave. The VCO is a square wave whose frequency is set by a
//      voltage, either from a pin, or the SLF's triangle. Noise is a shift register's bits through a filter, made square again.
//      The mixer has one of these, or some of them ANDed, or nothing :
//
//          C B A   0 VCO           1 SLF           2 noise         3 VCO and noise
//                  4 SLF, noise    5 all three     6 SLF, VCO      7 nothing
//
//      That is made louder and quieter by the envelope. A capacitor is charged (the attack) while a signal is high, and
//      discharged (the decay) while it is low. Pins 1 and 2 choose the signal :
//
//          1 2     0 the VCO       1 always high   2 the one shot  3 every second cycle of the VCO
//
//      The VCO's capacitor goes from 0.33V to 0.35V above the control voltage, so its frequency is in proportion to one over
//      that distance : about 100 to 1 over the SLF's 0.33V to 2.37V. The envelope isn't heard below about 0.9V of its 4.4V.
//

#include <string.h>
#include "sn76477_module.h"

#define SLF_LOW         (0.33f)                                                     // Volts, the ends of the SLF's triangle
#define SLF_HIGH        (2.37f)
#define VCO_LEAST       (0.02f)                                                     // How far the VCO's capacitor goes with 0V
#define NOISE_RISES     (0.67f)                                                     // The filter's level at which its output
#define NOISE_FALLS     (0.15f)                                                     // goes high, and low
#define HEARD_FROM      (0.2f)                                                      // The envelope isn't heard below this
#define TWO_PI          (6.2831853f)
#define SHIFT_START     (0x7FFF)

#define MIX_NOTHING     (7)

void SNTReset(SNT76477 *s) {
    memset(s,0,sizeof(*s));
    s->shift = SHIFT_START;
    s->pins.inhibit = true;s->pins.mixer = MIX_NOTHING;
}

/**
 * @brief      Its pins have changed.
 */
void SNTSetPins(SNT76477 *s,const SNTPINS *pins) {
    if (s->pins.inhibit && !pins->inhibit) s->oneShotLeft = pins->oneShotTime;      // It starts
    if (s->pins.oneShotTime != pins->oneShotTime && s->oneShotLeft != 0) s->oneShotLeft = pins->oneShotTime;
    s->pins = *pins;
}

bool SNTIsSilent(const SNT76477 *s) { return s->pins.inhibit || s->pins.mixer == MIX_NOTHING; }

/**
 * @brief      Move an oscillator on.
 *
 * @return     true if it has begun another cycle
 */
static inline bool _Turn(float *phase,float cycles) {
    *phase += cycles;
    if (*phase < 1.0f) return false;
    *phase -= (float)(int)*phase;
    return true;
}

/**
 * @brief      Move it all on, by a time much shorter than anything that can be heard.
 */
float SNTRun(SNT76477 *s,float seconds) {
    const SNTPINS *p = &s->pins;
    _Turn(&s->slfPhase,p->slfHz * seconds);
    const bool slf = s->slfPhase < 0.5f;
    float volts = p->vcoVolts;
    if (p->vcoFromSLF) volts = SLF_LOW + (SLF_HIGH - SLF_LOW) * 2.0f * (slf ? s->slfPhase : 1.0f - s->slfPhase);
    if (_Turn(&s->vcoPhase,p->vcoHz * VCO_LEAST / (volts + VCO_LEAST) * seconds)) s->vcoAlternate = !s->vcoAlternate;
    const bool vco = s->vcoPhase < 0.5f;

    if (_Turn(&s->noisePhase,p->noiseClockHz * seconds)) {
        const uint32_t bit = (s->shift ^ (s->shift >> 1)) & 1;                      // (15 bits)
        s->shift = (s->shift >> 1) | (bit << 14);
    }
    float move = TWO_PI * p->noiseFilterHz * seconds;
    if (move > 1.0f) move = 1.0f;
    s->noiseLevel += (((s->shift & 1) ? 1.0f : 0.0f) - s->noiseLevel) * move;
    if (s->noiseLevel > NOISE_RISES) s->noiseHigh = true; else if (s->noiseLevel < NOISE_FALLS) s->noiseHigh = false;

    if (s->oneShotLeft > 0) { s->oneShotLeft -= seconds;if (s->oneShotLeft < 0) s->oneShotLeft = 0; }
    bool attack = true;
    switch (p->envelope) {
        case 0: attack = vco;break;
        case 2: attack = s->oneShotLeft != 0;break;                                 // (Negative is for ever.)
        case 3: attack = vco && s->vcoAlternate;break;
    }
    if (p->inhibit) attack = false;
    s->envelopeLevel += attack ? seconds / p->attackTime : -seconds / p->decayTime;
    if (s->envelopeLevel > 1.0f) s->envelopeLevel = 1.0f;
    if (s->envelopeLevel < 0.0f) s->envelopeLevel = 0.0f;
    if (SNTIsSilent(s) || s->envelopeLevel <= HEARD_FROM) return 0;

    bool high = true;
    switch (p->mixer) {
        case 0: high = vco;break;
        case 1: high = slf;break;
        case 2: high = s->noiseHigh;break;
        case 3: high = vco && s->noiseHigh;break;
        case 4: high = slf && s->noiseHigh;break;
        case 5: high = slf && vco && s->noiseHigh;break;
        case 6: high = slf && vco;break;
    }
    const float level = p->volume * (s->envelopeLevel - HEARD_FROM) / (1.0f - HEARD_FROM);
    return high ? level : -level;
}
