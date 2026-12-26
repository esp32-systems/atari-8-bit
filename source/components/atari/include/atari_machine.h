// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atari_machine.h
//      Purpose :   The Atari : its models, chips, clock, and running it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "atari_memory.h"
#include "antic_module.h"
#include "gtia_module.h"
#include "pokey_module.h"
#include "pia_module.h"
#include "roms_module.h"

#define ATARI_MAX_SPEED (16)
#define ATARI_NEVER     (INT64_MAX / 2)
#define ATARI_LINES     (ANT_LAST_LINE - ANT_FIRST_LINE)
#define ATARI_DRIVES    (4)

//      The ROMs, in the order that ATASetROMs() has them
typedef enum { ROM_XL,ROM_BASIC_C,ROM_BASIC_B,ROM_BASIC_A,ROM_MATHS,ROM_B_LOW,ROM_B_HIGH,ROM_A_LOW,ROM_A_HIGH,ROM_PAL_LOW,ROM_PAL_HIGH,
               ROM_1200_LOW,ROM_1200_HIGH,ROM_600,ROM_XEGS,ATARI_ROMS } ATARIROM;

enum { MODEL_130XE,MODEL_65XE,MODEL_800XL,MODEL_600XL,MODEL_1200XL,MODEL_800,MODEL_400,MODEL_XEGS,MODELS };

typedef struct {
    const char *name;
    int ram;                                                                        // K
    bool isXL;                                                                      // Port B is the memory control, not joysticks
    bool hasBASIC;                                                                  // Built in
    bool hasBanks;                                                                  // The 130XE's
} ATARIMODEL;

typedef struct {
    int model;
    ANTIC antic;
    GTIA gtia;
    POKEY pokey;
    PIA pia;
} ATARI;
extern ATARI atari;

typedef struct { uint8_t pixels[GTI_PIXELS],line; } __attribute__((aligned(4))) ATARILINE;

typedef struct {
    uint64_t cycles,busy;                                                           // CPU cycles, and microseconds
    uint32_t frames,drawn;
    int outOfStep;                                                                  // With the display, microseconds. -1 : not kept
} ATARISTATISTICS;

//      atari_machine.c
bool ATAInitialise(void);                                                           // Early, for its memory. false if there isn't enough
void ATASetROMs(const ROMFILE *roms);                                               // Then these, in ATARIROM's order, before ATAReset()
const uint8_t *ATAGetROM(int rom);                                                  // NULL : it isn't there
const ATARIMODEL *ATAGetModelInfo(int model);
const char *ATAMissingROMs(int model);                                              // The files that it can't start without, or ""
void ATAReset(void);                                                                // Turn it off, and on
void ATAPressReset(void);                                                           // The key
void ATASetModel(int model);                                                        // These six are from the next reset.
int ATAGetModel(void);
void ATASetPAL(bool on);
bool ATAIsPAL(void);
void ATASetBASIC(bool on);
void ATASetArtifacts(int n);
int ATAGetArtifacts(void);
bool ATAHasBASIC(void);
void ATARunFrame(bool draw);
int64_t ATAClock(void);                                                             // Cycles since the start
int ATAClockRate(void);                                                             // and how many are in a second
int ATALine(void);                                                                  // Where it is in the frame
void ATASetTurbo(bool on);                                                          // The 6502's
bool ATAGetTurbo(void);
void ATAAdjustTurbo(int taken,int most);
uint8_t ATAReadChip(uint16_t a,int left);                                           // $D000-$D7FF, for the CPU
void ATAWriteChip(uint16_t a,uint8_t d,int left);
//      atari_run.c
bool ATAUpdate(void);                                                               // Run a frame, if it is time for one
void ATASetSpeed(int times);                                                        // 0 is flat out
int ATAGetSpeed(void);
void ATAPause(bool on);
bool ATAIsPaused(void);
void ATARunFrames(uint32_t frames);                                                 // Then pause
uint32_t ATAFramesLeft(void);
void ATADrawNextFrame(void);
ATARISTATISTICS *ATAGetStatistics(void);
//      atari_video.c
bool VIDInitialise(void);
bool VIDReady(void);                                                                // The last frame has all been drawn
void VIDFrame(void);                                                                // One has ended
void VIDFlush(void);                                                                // Wait until it has
void VIDRedraw(void);                                                               // All of the next
void VIDSetPAL(bool on);                                                            // Its colours
bool VIDIsWanted(int line,const void *from,int size,const void *more,int moreSize); // Of a frame's lines, each in turn : is what it is made from new ?
void VIDLine(int line,const uint8_t *pixels);
//      atari_keyboard.c
enum { PAD_UP = 1,PAD_DOWN = 2,PAD_LEFT = 4,PAD_RIGHT = 8,PAD_FIRE = 16 };
enum { CONSOLE_START = 1,CONSOLE_SELECT = 2,CONSOLE_OPTION = 4 };
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
void KEYSetPad(int n,uint8_t bits);                                                 // From a gamepad,
void KEYHoldPad(int n,uint8_t bits);                                                // and from control.py
uint8_t KEYGetPad(int n);
void KEYHoldConsole(uint8_t keys);                                                  // CONSOLE_xxx, from control.py
//      atari_disk.c
bool DSKInsert(int drive,const char *name);                                         // An .atr or .xfd file on the storage, or "" for none
bool DSKInsertData(int drive,const char *name,uint8_t *data,int size);              // Or one that has been read (freed here)
bool DSKCreate(const char *name);                                                   // Make an empty one's file : .atr, for DOS 2
const char *DSKWhere(int drive);
void DSKSetFast(bool on);                                                           // Catch the OS's routine
bool DSKGetFast(void);
void DSKReset(void);                                                                // Also saves what has been written
void DSKUpdate(void);                                                               // Save it, when it is quiet. Call it each frame
void DSKSent(uint8_t d,int64_t at,int bitCycles);                                   // From POKEY
void DSKSetCommand(bool isLow);                                                     // The command line
void DSKRun(int64_t now);
int64_t DSKNext(void);
uint8_t DSKSum(const uint8_t *p,int count);
//      atari_tape.c
enum { TPE_OK = 1,TPE_TIMEOUT = 138,TPE_BAD_SUM = 143 };                            // What the OS says
bool TPEInsert(const char *name);                                                   // A .cas file on the storage, or "" for none
bool TPEInsertData(const char *name,uint8_t *data,int size);                        // Or one that has been read (freed here)
bool TPENew(const char *name);                                                      // An empty one. The file is made when something is recorded
const char *TPEWhere(void);
int TPEPercent(void);
void TPERewind(void);
bool TPEIsBASIC(void);                                                              // For CLOAD. Others start by themselves
void TPEStart(void);                                                                // After ATAReset() : start it. For BASIC, type CLOAD too
bool TPEIsBooting(void);                                                            // One that starts by itself is being started
void TPEReset(void);                                                                // 
void TPEUpdate(void);                                                               // Each frame
void TPESetMotor(bool on);
bool TPEIsMoving(void);
bool TPEIsTurning(void);                                                            // The quick way, and it has just been listened to
void TPERun(int64_t now);
int64_t TPENext(void);
bool TPEIsLow(int64_t now);                                                         // The signal
void TPELoseByte(int64_t now);                                                      // POKEY's receiver has been reset.
void TPESent(uint8_t d,int64_t at,int bitCycles);                                   // From POKEY
int TPEWrite(uint16_t from,int count,bool isClose);                                 // At once, for the OS's routine. TPE_xxx, or -1 : there is no tape
bool DSKTrapped(void);                                                              // The CPU has stopped : false if it wasn't one of these
//      atari_program.c
bool PRGInsert(const char *name);                                                   // An .xex, .com, .rom or .car file on the storage, or "" for none
bool PRGInsertData(const char *name,uint8_t *data,int size);
const char *PRGWhere(void);
bool PRGIsProgram(void);                                                            // It is to be loaded, not a cartridge
void PRGReset(void);                                                                // Put the cartridge in
void PRGStart(void);                                                                // The OS wants to start from a disk : load it instead
void PRGGoOn(void);                                                                 // It is at ATARI_TRAP.
bool PRGAccess(uint8_t a,uint8_t d,bool isWrite);                                   // $D500-$D5FF
//      atari_sound.c
bool AUDInitialise(int sampleRate);
void AUDReset(int64_t now);
void AUDWrite(int reg,uint8_t d,int64_t now);                                       // POKEY's
void AUDSpeaker(bool isOn,int64_t now);                                             // GTIA's
void AUDAdvance(int64_t now);
void AUDFill(int16_t *stereo,int frames);
