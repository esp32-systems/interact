// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      interact_video.c
//      Purpose :   The Interact's picture : 112 x 77 dots, 4 colours at once.
//      Date :      30th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Each row is 32 bytes from $4000, of 4 dots, the left one in bits 0-1. The last 16 of the 128 dots across aren't shown,
//      nor what is after 77 rows. A dot's two bits choose one of four colours, and each of those is any of 8 : bit 0 is red, 1
//      green, 2 blue. Colour 2 can be half as bright.
//
//          $1000   bits 0-2 colour 0, 3-5 colour 2
//          $1800   bits 0-2 colour 1, 3-5 colour 3, 6 colour 2 is half as bright
//
//      On the display a dot is 8 pixels by 9, so it is 896 x 693, about the shape of a television's. A row is drawn when its
//      first line is reached, so colours can change down the screen, and only if it isn't the same as it was in the last frame.
//

#include <string.h>
#include "interact_module.h"
#include "display_module.h"

#define DOT_W           (8)                                                         // Pixels
#define DOT_H           (9)
#define ROW_BYTES       (32)                                                        // In memory,
#define SHOWN_BYTES     (IFC_VIDEO_WIDTH / 4)                                       // and those that are seen
#define LEFT            ((DSP_WIDTH - IFC_VIDEO_WIDTH * DOT_W) / 2)
#define TOP             ((DSP_HEIGHT - IFC_VIDEO_HEIGHT * DOT_H) / 2)
_Static_assert(DOT_H <= DSP_ROW_LINES,"The board's display can't output so many lines at once");

#define FULL            (255)
#define HALF            (128)

typedef struct {
    uint8_t dots[SHOWN_BYTES];
    uint8_t colours[4];                                                             // 0-7, and 8 for half as bright
} ROW;

static uint8_t colours[4];
static bool isHalf = false;
static ROW drawn[IFC_VIDEO_HEIGHT];                                                 // What is on the display
static bool isDrawn[IFC_VIDEO_HEIGHT];

void IFCVideoRedraw(void) { memset(isDrawn,0,sizeof(isDrawn)); }

void IFCVideoReset(void) {
    memset(colours,0,sizeof(colours));
    isHalf = false;
}

void IFCVideoSetA(uint8_t data) {
    colours[0] = data & 7;colours[2] = ((data >> 3) & 7) | (isHalf ? 8 : 0);
}

void IFCVideoSetB(uint8_t data) {
    isHalf = (data & 0x40) != 0;
    colours[1] = data & 7;colours[3] = (data >> 3) & 7;
    colours[2] = (colours[2] & 7) | (isHalf ? 8 : 0);
}

void IFCVideoRow(int row) {
    ROW now;
    memcpy(now.dots,IFCGetScreen() + row * ROW_BYTES,SHOWN_BYTES);
    memcpy(now.colours,colours,sizeof(colours));
    if (isDrawn[row] && memcmp(&now,&drawn[row],sizeof(now)) == 0) return;
    drawn[row] = now;isDrawn[row] = true;
    uint8_t *buffer = DSPRowBuffer(),*out = buffer + LEFT * DSP_BYTES_PER_PIXEL;
    for (int x = 0;x < IFC_VIDEO_WIDTH;x++) {
        const uint8_t c = now.colours[(now.dots[x >> 2] >> ((x & 3) * 2)) & 3];
        const uint8_t level = (c & 8) ? HALF : FULL;
        const uint8_t b = (c & 4) ? level : 0,g = (c & 2) ? level : 0,r = (c & 1) ? level : 0;
        for (int i = 0;i < DOT_W;i++) { *out++ = b;*out++ = g;*out++ = r; }
    }
    DSPRowOutput(buffer,LEFT * DSP_BYTES_PER_PIXEL,IFC_VIDEO_WIDTH * DOT_W * DSP_BYTES_PER_PIXEL,TOP + row * DOT_H,DOT_H);
}
