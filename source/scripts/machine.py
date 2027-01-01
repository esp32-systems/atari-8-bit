#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the Atari in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

import time
from control import *

NAME = "the Atari"
GREETING = "ATARI8CONTROL"
ROMS = "atari-8-bit"
HAS = "tape rewind try turbo sound network profile regs load type joy screen"
FRAME_RATE = 1789773 / (262 * 114)   # 59.92 frames a second, for NTSC. PAL is 49.86
REGISTERS = ["A","X","Y","S","P","PC"]
FLAGS = ("P","NV-BDIZC")
JOYSTICK = { "up":1,"down":2,"left":4,"right":8,"fire":16 }
PLAYERS = { "1":"1","2":"2","3":"3","4":"4" }
DRIVES = { "a":"0","b":"1","c":"2","d":"3" }
START_WORD = "PROGRAM"
START_DIRECTORY = "/software/atari-8-bit"

CONSOLE = { "start":1,"select":2,"option":4 }
MODELS = [ "130xe","65xe","800xl","600xl","1200xl","800","400","xegs" ]              # atari_machine.h's order

def ScreenLines(link):                                                          # Of BASIC's screen
    d = ReadMemory(link,int.from_bytes(ReadMemory(link,0x58,2),"little"),960)
    def Letter(c):
        c &= 0x7F
        return chr(c + 32) if c < 64 else " " if c < 96 or c == 127 else chr(c)
    return [ "".join(Letter(b) for b in d[y * 40:y * 40 + 40]).rstrip() for y in range(24) ]

@Command("start [name | -]","what program is in, or start one that is on the storage","media",(0,1))
def Start(link,storage,words,args):
    ShowIn("program",Text(link.Command("PROGRAM",*[ Given(w) for w in words ],timeout = 60)))

@Command("reset [model] [pal | ntsc] [basic | nobasic]","turn it off and on, perhaps as another : 130xe 65xe 800xl 600xl 1200xl 800 400 xegs",words = (0,3))
def ResetCommand(link,storage,words,args):
    now = [ int(n,16) for n in link.Command("RESET").split() ]
    for w in words:
        if w.lower() in MODELS: now[0] = MODELS.index(w.lower())
        elif w in ("pal","ntsc"): now[1] = int(w == "pal")
        elif w in ("basic","nobasic"): now[2] = int(w == "basic")
        else: raise ControlError("reset [" + " | ".join(MODELS) + "] [pal | ntsc] [basic | nobasic]")
    if words: link.Command("RESET",*[ "{0:X}".format(n) for n in now ])

@Command("resetkey","press RESET","input")
def ResetkeyCommand(link,storage,words,args):
    link.Command("RESETKEY")

@Command("console <keys> ...","press start, select or option, one after another. Those joined with + go together","input",words = (1,MANY))
def ConsoleCommand(link,storage,words,args):
    for keys in words:
        if any(k not in CONSOLE for k in keys.lower().split("+")): raise ControlError("The keys are start, select and option")
        link.Command("CONSOLE","{0:X}".format(sum(CONSOLE[k] for k in keys.lower().split("+"))))
        time.sleep(0.15)
        link.Command("CONSOLE","0")
        time.sleep(0.1)

@Command("chips","POKEY's registers, the PIA's, and some of ANTIC's","memory")
def ChipsCommand(link,storage,words,args):
    d = bytes.fromhex(link.Command("CHIPS"))
    print("POKEY",d[:16].hex(" ").upper())
    print("PIA   A {0:02X} B {1:02X}, directions {2:02X} {3:02X}, controls {4:02X} {5:02X}".format(*d[16:22]))
    print("ANTIC DMACTL {0:02X} CHACTL {1:02X} list {3:02X}{2:02X} PMBASE {4:02X} CHBASE {5:02X} NMIEN {6:02X} NMIST {7:02X}".format(*d[22:30]))
