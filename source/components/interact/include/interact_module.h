// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      interact_module.h
//      Purpose :   The Interact Family Computer : the machine.
//      Date :      30th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

#define IFC_ROM_SIZE        (0x0800)
#define IFC_CLOCK           (2000000)                                               // The 8080 at 2MHz
#define IFC_LINE_CYCLES     (127)                                                   // An NTSC line, 63.5us
#define IFC_FRAME_LINES     (262)
#define IFC_FRAME_CYCLES    (IFC_LINE_CYCLES * IFC_FRAME_LINES)
#define IFC_FRAME_US        (IFC_FRAME_CYCLES / (IFC_CLOCK / 1000000))              // 16637 : 60.1 a second

//
//      The machine (interact_machine.c)
//
void IFCSetROM(const uint8_t *rom);                                                 // It is copied
void IFCInitialise(void);                                                           // After IFCSetROM()
void IFCReset(bool clear);                                                          // The button, or (clear) turned off and on
void IFCRunFrame(bool draw);                                                        // A 60th of a second ; false : it isn't drawn
void IFCSetMemory(int k);                                                           // 16 or 48K, then turn it off and on
int IFCGetMemory(void);
uint8_t IFCRead(uint16_t address);                                                  // As the CPU sees it (I/O too)
uint8_t IFCPeek(uint16_t address);                                                  // With nothing else happening
void IFCWrite(uint16_t address,uint8_t data);
const uint8_t *IFCGetScreen(void);                                                  // $4000
uint32_t IFCLines(void);                                                            // Lines of the television, ever
int IFCLineTime(void);                                                              // Cycles into this one
bool IFCIsWaitingForKey(void);                                                      // The ROM's KYWAIT has run in the last two frames
bool IFCIsKeyUnread(void);                                                          // The ROM has one that nothing has taken yet
void IFCGetDebugInfo(int n,char *buffer);                                           // A name, a tab and a value
extern uint64_t ifcTimeCPU,ifcTimeVideo,ifcTimeOther;                               // Microseconds spent, in all

//
//      Running it at the right speed, and starting a tape (interact_run.c)
//
#define IFC_MAX_SPEED       (16)
bool IFCUpdate(void);                                                               // Call it all the time : true if it ran a frame
void IFCStartClock(void);
void IFCSetSpeed(int times);                                                        // Times real speed, 0 for flat out
int IFCGetSpeed(void);
void IFCPause(bool on);
bool IFCIsPaused(void);
void IFCSetFastTape(bool on);                                                       // Flat out while the tape turns
bool IFCHasFastTape(void);
bool IFCIsFast(void);                                                               // Flat out now, so no sound is made
void IFCRunFrames(uint32_t frames);                                                 // Run some, then pause
uint32_t IFCFramesLeft(void);
uint32_t IFCGetFrameCount(void);
uint32_t IFCGetFramesDrawn(void);
void IFCDrawNextFrame(void);                                                        // Whatever else
const char *IFCBuildCommit(void);
void IFCBootStart(bool loadTape,const char *text);                                  // Turn it on, press L for the tape, then type
void IFCBootStop(void);

//
//      The picture (interact_video.c)
//
#define IFC_VIDEO_FIRST     (18)                                                    // The line of the frame that it starts on
#define IFC_VIDEO_WIDTH     (112)
#define IFC_VIDEO_HEIGHT    (77)
#define IFC_ROW_LINES       (3)                                                     // Each row of dots is so many lines
void IFCVideoReset(void);
void IFCVideoSetA(uint8_t data);                                                    // $1000, $1800 : the colours
void IFCVideoSetB(uint8_t data);
void IFCVideoRow(int row);                                                          // Draw it, if it has changed
void IFCVideoRedraw(void);                                                          // All of it, at the next frame

//
//      Sound (interact_sound.c)
//
void IFCSoundInitialise(void);
void IFCSoundReset(void);
void IFCSoundWrite(int n,uint8_t data);                                             // 0-3 $2000-$2003, 4-7 $2800-$2803
void IFCSoundMixer(uint8_t data);                                                   // $3000, bits 0-2
void IFCSoundBit(bool on);                                                          // $1800, bit 7
void IFCSoundTape(bool on);                                                         // What is read from the tape
void IFCSoundEndFrame(void);
void IFCSoundState(char *buffer,int size);                                          // For control.py

//
//      The keyboard, 7 rows of 8 (interact_keyboard.c), and typing
//
void IFCKeyboardReset(void);
void IFCKeyboardWait(void);                                                         // See no keys until they are all up
uint8_t IFCKeyboardRead(int row);                                                   // A 0 for each key down
void IFCKeyboardUpdate(void);                                                       // Each frame
bool IFCTypeText(const uint8_t *text,int count);                                    // false if it can't be typed
int IFCTypingLeft(void);                                                            // Characters still to be typed

//
//      The joysticks (interact_joystick.c) : 0 is the left hand one, 1 the right
//
enum { IFC_LEFT = 1,IFC_RIGHT = 2,IFC_UP = 4,IFC_DOWN = 8,IFC_FIRE = 16 };
void IFCJoystickUpdate(void);                                                       // Each frame
uint8_t IFCJoystickRead(void);                                                      // $3807
uint8_t IFCJoystickAnalogue(int channel);                                           // The A/D converter's
void IFCJoystickSet(int player,int bits);                                           // control.py's, until the next
void IFCJoystickSetKnob(int player,int value);                                      // 0-255
int IFCJoystickGetKnob(int player);
void IFCJoystickSetSwapped(bool on);                                                // The first player has the right hand one
bool IFCJoystickIsSwapped(void);

//
//      The tape (interact_tape.c)
//
bool IFCTapeInsert(const char *name);                                               // NULL or "" takes it out
const char *IFCTapeName(void);                                                      // "" if there is none
void IFCTapeRewind(void);
int IFCTapePosition(void);                                                          // Percent
void IFCTapeSetMotor(bool on);                                                      // $1000, bit 6
bool IFCTapeIsTurning(void);                                                        // and there is more on it, or it is being written
bool IFCTapeLine(void);                                                             // A line has gone by. The bit now, for $3000
void IFCTapeWrite(bool level);                                                      // $1000, bit 7
