#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the Interact in control.py.
#       Date :      30th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

from control import *

NAME = "the Interact"
GREETING = "INTERACTCONTROL"
ROMS = "interact"
HAS = "start try tape rewind sound regs type menu joy"
FRAME_RATE = 60.1
PARTS = [("8080","the 8080, the tape, and sound when a program changes it"),("Video","making the picture"),("Others","the rest of the sound, the keyboard and joysticks")]
REGISTERS = ["AF","BC","DE","HL","SP","PC","IFF"]
FLAGS = ("AF","SZ-A-P-C")
START_DIRECTORY = "/software/interact"
LOAD_AT = None
TYPING = None                                                                   # It says

@Command("memory [16 | 48]","how much there is, in K. Changing it turns it off and on",words = (0,1))
def MemoryCommand(link,storage,words,args):
    print(link.Command("MEMORY",*words) + "K")

@Command("resetkey","press the reset button, which keeps the memory","input")
def ResetKeyCommand(link,storage,words,args):
    link.Command("RESETKEY")

@Command("knob [player] [value]","turn a joystick's knob, 0 to 128 (in decimal)","input",(0,2))
def KnobCommand(link,storage,words,args):
    if len(words) == 1: words = [ "1",words[0] ]
    for player in [ words[0] ] if words else [ "1","2" ]:
        if player not in ("1","2"): raise ControlError("The players are 1 and 2")
        print("{0} : {1}".format(player,int(link.Command("KNOB",int(player) - 1,*[ "{0:X}".format(int(w)) for w in words[1:] ]),16)))

@Command("voices","what the sound chip is doing")
def VoicesCommand(link,storage,words,args):
    v = [ int(x) for x in link.Command("VOICES").split() ]
    mixes = [ "the VCO","the SLF","noise","the VCO and noise","the SLF and noise","all three","the SLF and VCO","nothing" ]
    shapes = [ "the VCO","always on","the one shot","every second cycle of the VCO" ]
    print("latches (bits 7, 6) : {0}, mixer {1}".format(" ".join("{0:02b}".format(x) for x in v[:8]),v[8]))
    print("{0}, shaped by {1}{2}".format(mixes[v[9]],shapes[v[10]]," : inhibited" if v[11] else ""))
    print("SLF {0}Hz, VCO {1}, envelope {2}%".format(v[12] / 10,"from the SLF" if v[14] else "{0}Hz".format(v[13]),v[15]))
