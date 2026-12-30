// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      interact_keyboard.c
//      Purpose :   The Interact's keyboard, and typing into it.
//      Date :      30th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It has 7 rows of 8, at $3800 to $3806, which read 0 for a key that is down. The ROM's key number is the row x 8, and the
//      bit from 7 down to 0, so the numbers from 8 up are characters from "+" on, less 35. Here a key is that number.
//
//      From the PC, a letter is that key. The others go by the character : SHIFT 8 on the PC is *, which is a key by itself on
//      the Interact, so SHIFT is let go. As the ROM has it a letter alone is small, and with SHIFT a capital, but most programs
//      take them as the same. # & @ and some others aren't on it (the ROM has numbers for
//      : < > and @ as keys, but the first three are on the 7, 0 and 1, and there is no @).
//
//          RETURN      Return              BACK SPACE  Backspace, Delete       TAB     Tab
//          CONTROL     Ctrl                SHIFT LOCK  Caps Lock               SHIFT   Shift
//
//      The ROM looks 60 times a second, and takes a key that it has seen twice, if it is the only one down. A typed key is
//      held for long enough for that. The next waits until the program has taken it, or two seconds. BASIC throws away what is
//      pressed while it is busy, so after RETURN it also waits until the screen has been still for a while.
//

#include <string.h>
#include "interact_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"

#define KEYS            (56)
#define SHIFT           (0)                                                         // Key numbers
#define CONTROL         (1)
#define SHIFT_LOCK      (2)
#define BACK_SPACE      (3)
#define TAB             (4)
#define RETURN          (5)
#define SPACE           (6)

#define SCREEN_SIZE     (IFC_VIDEO_HEIGHT * 32)
#define TYPE_MAX        (1024)                                                      // Waiting to be typed, at most
#define DOWN_FRAMES     (4)                                                         // A key is held so long,
#define UP_FRAMES       (4)                                                         // then let go so long,
#define UNREAD_FRAMES   (120)                                                       // and at most this until it is taken.
#define STILL_FRAMES    (15)                                                        // After RETURN, the screen is still for this,
#define BUSY_FRAMES     (600)                                                       // or this has gone by

//
//      What each key gives, by itself and with SHIFT, from the ROM.
//
static const char plain[KEYS + 1]   = "\1\1\1\b\t\n *+,-./0123456789\1;\1=\1?\1abcdefghijklmnopqrstuvwxyz";
static const char shifted[KEYS + 1] = "\1\1\1\b\t\n *^,_./<>\"'$%!:()\1;\1=\1?\1ABCDEFGHIJKLMNOPQRSTUVWXYZ";

//
//      What the PC's keys give (US layout), from KEY_1 ($1E) to KEY_SLASH ($38). \1 is nothing.
//
static const char pcPlain[]   = "1234567890\n\1\b\t -=[]\\\1;'`,./";
static const char pcShifted[] = "!@#$%^&*()\n\1\b\t _+{}|\1:\"~<>?";

static const uint8_t otherKeys[][2] = {                                             // USB code, the Interact's key
    { KEY_KPENTER,RETURN },{ KEY_DELETE,BACK_SPACE },{ KEY_LEFTCTRL,CONTROL },{ KEY_CAPSLOCK,SHIFT_LOCK }
};

static uint8_t matrix[8];                                                           // 1 for each key down
static bool waiting = false;                                                        // For all the keys to be let go

static char typing[TYPE_MAX];
static int typeStart = 0,typeCount = 0;
static int typedKey = -1;                                                           // The one that is being typed,
static uint8_t typedWith;                                                           // with SHIFT, or CONTROL
static int typedFrames;
static int stillFrames;                                                             // That the screen hasn't changed for
static uint32_t screenSum;

static inline void _Press(int key) { matrix[key >> 3] |= 0x80 >> (key & 7); }

/**
 * @brief      The key for a character.
 *
 * @param      c      The character
 * @param      isShifted  Set to whether SHIFT is needed
 *
 * @return     It, or -1 if there is none
 */
static int _Find(char c,bool *isShifted) {
    if (c < 2) return -1;
    const char *p = strchr(plain,c);
    *isShifted = p == NULL;
    if (p != NULL) return p - plain;
    p = strchr(shifted,c);
    return p == NULL ? -1 : p - shifted;
}

uint8_t IFCKeyboardRead(int row) { return ~matrix[row]; }

void IFCKeyboardReset(void) {
    memset(matrix,0,sizeof(matrix));
    typeStart = typeCount = 0;typedKey = -1;
}

/**
 * @brief      See no keys until they are all up, so the Interact doesn't get one that closed the menu.
 */
void IFCKeyboardWait(void) { waiting = true; }

static void _FromPC(void) {
    if (waiting) {
        for (int i = KEY_A;i < 256;i++) if (KBDIsUSBKeyDown(i)) return;
        waiting = false;
    }
    const bool pcShift = KBDIsUSBKeyDown(KEY_LEFTSHIFT) || KBDIsUSBKeyDown(KEY_RIGHTSHIFT);
    bool shift = pcShift;                                                           // Unless a key needs otherwise
    for (int code = KEY_A;code <= KEY_SLASH;code++) {
        if (!KBDIsUSBKeyDown(code)) continue;
        bool needs = pcShift;
        const char c = (code <= KEY_Z) ? 'a' + code - KEY_A : (pcShift ? pcShifted : pcPlain)[code - KEY_1];
        const int key = _Find(c,&needs);
        if (key < 0) continue;
        _Press(key);
        if (code > KEY_Z && key > SPACE) shift = needs;                             // (SHIFT stays with a letter, RETURN and so on.)
    }
    for (unsigned i = 0;i < sizeof(otherKeys) / sizeof(otherKeys[0]);i++) if (KBDIsUSBKeyDown(otherKeys[i][0])) _Press(otherKeys[i][1]);
    if (shift) _Press(SHIFT);
}

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

//
//      $01-$1A that aren't keys are CONTROL and a letter : $03 is CONTROL C.
//
static int _KeyFor(char c,uint8_t *with) {
    bool isShifted = false;
    if (c == '\r') c = '\n';
    int key = _Find(c,&isShifted);
    *with = isShifted ? SHIFT + 1 : 0;
    if (key < 0 && c > 0 && c < 27) { key = _Find(c + 'a' - 1,&isShifted);*with = CONTROL + 1; }
    return key;
}

/**
 * @brief      Add text to be typed.
 *
 * @return     false if a character has no key, or there is no room : nothing is added.
 */
bool IFCTypeText(const uint8_t *text,int count) {
    uint8_t with;
    if (typeCount + count > TYPE_MAX) return false;
    for (int i = 0;i < count;i++) if (_KeyFor(text[i],&with) < 0) return false;
    for (int i = 0;i < count;i++) typing[(typeStart + typeCount++) % TYPE_MAX] = text[i];
    return true;
}

int IFCTypingLeft(void) { return typeCount + (typedKey >= 0 ? 1 : 0); }

/**
 * @brief      Has what RETURN began finished ? It is asked each frame.
 */
static bool _IsStill(void) {
    const uint8_t *screen = IFCGetScreen();
    uint32_t sum = 0;
    for (int i = 0;i < SCREEN_SIZE;i++) sum = sum * 31 + screen[i];
    stillFrames = (sum == screenSum) ? stillFrames + 1 : 0;
    screenSum = sum;
    return stillFrames >= STILL_FRAMES || typedFrames >= BUSY_FRAMES;
}

static void _Type(void) {
    if (typedKey >= 0) {
        typedFrames++;
        const int after = typedFrames - DOWN_FRAMES - UP_FRAMES;
        if (after >= UNREAD_FRAMES || (after >= 0 && !IFCIsKeyUnread())) if (typedKey != RETURN || _IsStill()) typedKey = -1;
    }
    if (typedKey < 0) {
        if (typeCount == 0) return;
        typedKey = _KeyFor(typing[typeStart],&typedWith);typedFrames = 0;stillFrames = 0;
        typeStart = (typeStart + 1) % TYPE_MAX;typeCount--;
    }
    if (typedFrames >= DOWN_FRAMES) return;
    _Press(typedKey);
    if (typedWith != 0) _Press(typedWith - 1);
}

/**
 * @brief      The matrix, from the keys held on the PC, and what is being typed.
 */
void IFCKeyboardUpdate(void) {
    memset(matrix,0,sizeof(matrix));
    _FromPC();
    _Type();
}
