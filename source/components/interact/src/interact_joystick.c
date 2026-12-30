// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      interact_joystick.c
//      Purpose :   The two joysticks, each with a fire button and a knob.
//      Date :      30th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      $3807 has a 0 for each way that they are pushed : the left hand one in bits 0-3 (left, right, up, down), and the right
//      hand one in 4-7. Their fire buttons and knobs are on the A/D converter, whose channel is chosen by $3000 :
//
//          1 the left hand one's fire button, 2 its knob, 4 the right hand one's button, 5 its knob
//
//      A button that isn't pressed reads $80, and 0 when it is. A knob gives 0 to $80 : the diagnostic tape's
//      gauges are from one to the other.
//
//      The first player's is the first gamepad, and on the keyboard the arrow keys, with right Ctrl or right Alt to fire. Page
//      Up and Page Down turn the knob. The second player's is the second gamepad, and the numeric pad : 8 4 6 2, 0 to fire, 7
//      and 9 for the knob. On a gamepad the right stick, or the shoulder buttons, turn it. The mouse turns the first player's, and
//      its button fires, whichever of them moved last.
//

#include "interact_module.h"
#include "hid_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"
#include "display_module.h"

#define PLAYERS         (2)
#define STICK_PUSHED    (64)                                                        // Of 127
#define KNOB_STEP       (2)                                                         // A frame, by a key or button
#define KNOB_CENTRE     (0x40)
#define KNOB_MOST       (0x80)
#define BUTTON_UP       (0x80)

enum { LESS = 32,MORE = 64 };                                                       // Turn the knob

static const struct { uint16_t button;uint8_t is; } buttons[] = {
    { HIDPAD_A,IFC_FIRE },{ HIDPAD_B,IFC_FIRE },{ HIDPAD_X,IFC_FIRE },{ HIDPAD_Y,IFC_FIRE },{ HIDPAD_LB,LESS },{ HIDPAD_RB,MORE },
    { HIDPAD_UP,IFC_UP },{ HIDPAD_DOWN,IFC_DOWN },{ HIDPAD_LEFT,IFC_LEFT },{ HIDPAD_RIGHT,IFC_RIGHT }
};
static const struct { uint8_t player,usb,is; } keys[] = {
    { 0,KEY_LEFT,IFC_LEFT },{ 0,KEY_RIGHT,IFC_RIGHT },{ 0,KEY_UP,IFC_UP },{ 0,KEY_DOWN,IFC_DOWN },
    { 0,KEY_RIGHTCTRL,IFC_FIRE },{ 0,KEY_RIGHTALT,IFC_FIRE },{ 0,KEY_PAGEUP,LESS },{ 0,KEY_PAGEDOWN,MORE },
    { 1,KEY_KP4,IFC_LEFT },{ 1,KEY_KP6,IFC_RIGHT },{ 1,KEY_KP8,IFC_UP },{ 1,KEY_KP2,IFC_DOWN },{ 1,KEY_KP5,IFC_DOWN },
    { 1,KEY_KP0,IFC_FIRE },{ 1,KEY_KP7,LESS },{ 1,KEY_KP9,MORE }
};

static uint8_t state[PLAYERS],asIf[PLAYERS];                                        // asIf is control.py's
static int knobs[PLAYERS] = { KNOB_CENTRE,KNOB_CENTRE };
static bool isSwapped = false;

void IFCJoystickSet(int player,int bits) { asIf[player & 1] = bits; }
void IFCJoystickSetKnob(int player,int value) { knobs[player & 1] = (value < 0) ? 0 : (value > KNOB_MOST) ? KNOB_MOST : value; }
int IFCJoystickGetKnob(int player) { return knobs[player & 1]; }
void IFCJoystickSetSwapped(bool on) { isSwapped = on; }
bool IFCJoystickIsSwapped(void) { return isSwapped; }

static uint8_t _ReadPad(int n) {
    const HIDGAMEPAD *pad = HIDReadGamepad(n);
    uint8_t now = 0;
    if (pad == NULL || !pad->connected) return 0;                                   // (Not the keys standing in for one)
    for (unsigned i = 0;i < sizeof(buttons) / sizeof(buttons[0]);i++) if (pad->buttons & buttons[i].button) now |= buttons[i].is;
    now |= (pad->lx < -STICK_PUSHED) ? IFC_LEFT : (pad->lx > STICK_PUSHED) ? IFC_RIGHT : 0;
    now |= (pad->ly < -STICK_PUSHED) ? IFC_UP : (pad->ly > STICK_PUSHED) ? IFC_DOWN : 0;
    now |= (pad->rx < -STICK_PUSHED) ? LESS : (pad->rx > STICK_PUSHED) ? MORE : 0;
    return now;
}

/**
 * @brief      The mouse turns the first player's knob.
 */
static uint8_t _ReadMouse(void) {
    static int32_t lastX = -1;
    int32_t x,y,pressed;
    HIDGetMouseStatus(&x,&y,&pressed);
    if (lastX >= 0 && x != lastX) IFCJoystickSetKnob(0,x * (KNOB_MOST + 1) / DSP_WIDTH);
    lastX = x;
    return (pressed & 1) ? IFC_FIRE : 0;
}

void IFCJoystickUpdate(void) {
    for (int n = 0;n < PLAYERS;n++) state[n] = _ReadPad(n) | asIf[n];
    state[0] |= _ReadMouse();
    for (unsigned i = 0;i < sizeof(keys) / sizeof(keys[0]);i++) if (KBDIsUSBKeyDown(keys[i].usb)) state[keys[i].player] |= keys[i].is;
    for (int n = 0;n < PLAYERS;n++) {
        if (state[n] & LESS) IFCJoystickSetKnob(n,knobs[n] - KNOB_STEP);
        if (state[n] & MORE) IFCJoystickSetKnob(n,knobs[n] + KNOB_STEP);
    }
}

#define PLAYER_OF(hand) ((hand) ^ (isSwapped ? 1 : 0))                              // 0 left, 1 right

uint8_t IFCJoystickRead(void) {
    return ~((state[PLAYER_OF(0)] & 15) | ((state[PLAYER_OF(1)] & 15) << 4));
}

uint8_t IFCJoystickAnalogue(int channel) {
    switch (channel) {
        case 1: case 4: return (state[PLAYER_OF(channel >> 2)] & IFC_FIRE) ? 0 : BUTTON_UP;
        case 2: case 5: return knobs[PLAYER_OF(channel >> 2)];
    }
    return 0;
}
