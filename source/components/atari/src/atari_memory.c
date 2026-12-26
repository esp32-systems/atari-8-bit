// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atari_memory.c
//      Purpose :   Memory, and the 6502 that uses it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      There is a pointer for each page, for reading, for writing, and for ANTIC, which on a 130XE can see a different bank
//      from the 6502. NULL is the chips.
//
//          $4000-$7FFF     RAM, or one of the 130XE's four other banks
//          $5000-$57FF     RAM, or the self test, which is in the OS's ROM behind the chips
//          $8000-$9FFF     RAM, or the other half of a cartridge
//          $A000-$BFFF     RAM, or BASIC, or a cartridge, or the XEGS's game
//          $C000-$CFFF     The OS, or RAM. Nothing, on a 400 or 800
//          $D000-$D7FF     The chips
//          $D800-$FFFF     The OS, or RAM
//
//      To catch the OS's serial routine there is a JAM instruction in a copy of its page, which only fetching an instruction
//      sees. The OS reads its ROM to check it, and mustn't find it.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "atari_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define PAGES           (256)
#define CHIPS           (0xD0)                                                      // Pages
#define CHIPS_END       (0xD8)
#define BANK            (0x40)
#define BANK_END        (0x80)
#define SELF_TEST       (0x50)
#define SELF_TEST_END   (0x58)
#define LEFT_CARTRIDGE  (0xA0)
#define RIGHT_CARTRIDGE (0x80)
#define OS              (0xC0)
#define TRAP_PAGE       (ATARI_SIOV >> 8)
#define JAM             (0x02)

#define PORT_OS         (0x01)                                                      // Port B
#define PORT_NO_BASIC   (0x02)
#define PORT_NO_CPU     (0x10)
#define PORT_NO_ANTIC   (0x20)
#define PORT_NO_GAME    (0x40)                                                      // The XEGS's
#define PORT_NO_TEST    (0x80)

ATARIMEMORY atariMemory;
M65STATE cpu6502;

static const uint8_t *readPage[PAGES];                                              // NULL : the chips
static const uint8_t *fetchPage[PAGES];                                             // The same, but for the trap
static uint8_t *writePage[PAGES];
static const uint8_t *anticPage[PAGES];
static uint8_t nowhere[PAGES],empty[PAGES],trapped[PAGES];
static const uint8_t *osPage[PAGES - OS];                                           // The OS's ROM. Those at CHIPS are the self test. NULL : none
static const uint8_t *basic,*game,*cartridge[2];
static bool isTrapOn = false;

bool MEMInitialise(void) {
    #ifdef RUNTIME
    atariMemory.ram = malloc(ATARI_RAM);
    #else
    atariMemory.ram = heap_caps_malloc(ATARI_RAM,MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (atariMemory.ram == NULL) atariMemory.ram = heap_caps_malloc(ATARI_RAM,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
    memset(empty,0xFF,sizeof(empty));
    return atariMemory.ram != NULL;
}

const uint8_t *const *MEMGetAnticPages(void) { return anticPage; }

// *******************************************************************************************
//
//                                          The map
//
// *******************************************************************************************

/**
 * @brief      Work out where every page is, for the 6502 and for ANTIC.
 */
static void KEEPINRAM(_Map)(void) {
    const ATARIMODEL *m = ATAGetModelInfo(atari.model);
    const uint8_t port = m->isXL ? atariMemory.portB : 0xFF;
    const uint8_t *test = osPage[CHIPS - OS];
    const uint8_t *bank = atariMemory.ram + 0x10000 + ((port >> 2) & 3) * 0x4000;
    for (int p = 0;p < PAGES;p++) {
        uint8_t *ram = atariMemory.ram + p * 256;
        const bool isRAM = p < m->ram * 4;
        const uint8_t *read = isRAM ? ram : empty;
        uint8_t *write = isRAM ? ram : nowhere;
        const uint8_t *antic = read;
        if (p >= BANK && p < BANK_END && m->hasBanks) {
            const int at = (p - BANK) * 256;
            if (!(port & PORT_NO_CPU)) { read = bank + at;write = (uint8_t *)bank + at; }
            if (!(port & PORT_NO_ANTIC)) antic = bank + at;
        }
        const uint8_t *rom = NULL;
        if (p >= SELF_TEST && p < SELF_TEST_END && m->isXL && !(port & PORT_NO_TEST) && (port & PORT_OS) && test != NULL) rom = osPage[p - SELF_TEST + CHIPS - OS];
        if (p >= RIGHT_CARTRIDGE && p < LEFT_CARTRIDGE && cartridge[0] != NULL) rom = cartridge[0] + (p - RIGHT_CARTRIDGE) * 256;
        if (p >= LEFT_CARTRIDGE && p < OS) {
            if (cartridge[1] != NULL) rom = cartridge[1] + (p - LEFT_CARTRIDGE) * 256;
            else if (game != NULL && (port & PORT_NO_BASIC) && !(port & PORT_NO_GAME)) rom = game + (p - LEFT_CARTRIDGE) * 256;
            else if (basic != NULL && !(m->hasBASIC && (port & PORT_NO_BASIC))) rom = basic + (p - LEFT_CARTRIDGE) * 256;
        }
        if (p >= CHIPS && p < CHIPS_END) { readPage[p] = fetchPage[p] = anticPage[p] = NULL;writePage[p] = NULL;continue; }
        if (p >= OS && (port & PORT_OS) && osPage[p - OS] != NULL) rom = osPage[p - OS];
        if (rom != NULL) { read = antic = rom;write = nowhere; }
        readPage[p] = fetchPage[p] = read;writePage[p] = write;anticPage[p] = antic;
    }
    atariMemory.hasSIOTrap = isTrapOn && (port & PORT_OS);
    if (atariMemory.hasSIOTrap) {
        memcpy(trapped,readPage[TRAP_PAGE],PAGES);trapped[ATARI_SIOV & 0xFF] = JAM;
        fetchPage[TRAP_PAGE] = trapped;
    }
}

void KEEPINRAM(MEMSetPortB)(uint8_t pins) { if (pins != atariMemory.portB) { atariMemory.portB = pins;_Map(); } }
void MEMSetCartridge(const uint8_t *low,const uint8_t *high) { cartridge[0] = low;cartridge[1] = high;_Map(); }
bool MEMHasCartridge(void) { return cartridge[1] != NULL || (basic != NULL && !ATAGetModelInfo(atari.model)->hasBASIC); }
void MEMSetTrap(bool on) { isTrapOn = on;_Map(); }

static void _SetOS(int page,int rom,int size) {
    const uint8_t *data = ATAGetROM(rom);
    for (int p = 0;p < size / 256;p++) osPage[page + p - OS] = (data == NULL) ? NULL : data + p * 256;
}

/**
 * @brief      Choose the ROMs for this machine, and fill its memory as it is when it is turned on.
 */
void MEMReset(void) {
    memset(osPage,0,sizeof(osPage));
    const bool hasB = ATAGetROM(ROM_B_LOW) != NULL && ATAGetROM(ROM_B_HIGH) != NULL;
    const bool hasA = ATAGetROM(ROM_A_LOW) != NULL && ATAGetROM(ROM_A_HIGH) != NULL;
    const bool isPAL = (ATAIsPAL() || (!hasA && !hasB)) && ATAGetROM(ROM_PAL_LOW) != NULL && ATAGetROM(ROM_PAL_HIGH) != NULL;
    switch (atari.model) {
        case MODEL_400: case MODEL_800:
            _SetOS(0xD8,ROM_MATHS,0x800);
            _SetOS(0xE0,isPAL ? ROM_PAL_LOW : hasB ? ROM_B_LOW : ROM_A_LOW,0x1000);_SetOS(0xF0,isPAL ? ROM_PAL_HIGH : hasB ? ROM_B_HIGH : ROM_A_HIGH,0x1000);
            break;
        case MODEL_1200XL:  _SetOS(0xC0,ROM_1200_LOW,0x2000);_SetOS(0xE0,ROM_1200_HIGH,0x2000);break;
        case MODEL_600XL:   _SetOS(0xC0,(ATAGetROM(ROM_600) != NULL) ? ROM_600 : ROM_XL,0x4000);break;
        case MODEL_XEGS:
            _SetOS(0xC0,(ATAGetROM(ROM_XEGS) != NULL) ? ROM_XEGS : ROM_XL,0x4000);
            if (ATAGetROM(ROM_XEGS) != NULL) for (int p = 0;p < 64;p++) osPage[p] = ATAGetROM(ROM_XEGS) + 0x4000 + p * 256;
            break;
        default:            _SetOS(0xC0,ROM_XL,0x4000);break;
    }
    basic = NULL;game = (atari.model == MODEL_XEGS) ? ATAGetROM(ROM_XEGS) : NULL;
    const bool isXE = atari.model == MODEL_130XE || atari.model == MODEL_65XE || atari.model == MODEL_XEGS;
    if (ATAGetModelInfo(atari.model)->hasBASIC || (ATAHasBASIC() && !PRGIsProgram())) {      // (On the others it is a cartridge.)
        static const int best[2][3] = { { ROM_BASIC_B,ROM_BASIC_C,ROM_BASIC_A },{ ROM_BASIC_C,ROM_BASIC_B,ROM_BASIC_A } };
        for (int i = 0;i < 3 && basic == NULL;i++) basic = ATAGetROM(best[isXE][i]);
    }
    memset(atariMemory.ram,0,ATARI_RAM);
    atariMemory.portB = 0xFF;
    _Map();
}

/**
 * @brief      Take BASIC's cartridge out, until the next reset. (Where it is built in, OPTION is held instead.)
 */
void MEMTakeOutBASIC(void) {
    if (ATAGetModelInfo(atari.model)->hasBASIC) return;
    basic = NULL;
    _Map();
}

uint8_t MEMPeek(uint16_t a) {
    const uint8_t *p = readPage[a >> 8];
    return (p == NULL) ? 0xFF : p[a & 0xFF];
}

void MEMPoke(uint16_t a,uint8_t d) {
    uint8_t *p = writePage[a >> 8];
    if (p != NULL && p != nowhere) p[a & 0xFF] = d; else atariMemory.ram[a] = d;
}

// *******************************************************************************************
//
//                                         The 6502
//
// *******************************************************************************************

static inline __attribute__((always_inline)) uint8_t _Read(uint16_t a,int left) {
    const uint8_t *p = readPage[a >> 8];
    return __builtin_expect(p == NULL,0) ? ATAReadChip(a,left) : p[a & 0xFF];
}

static inline __attribute__((always_inline)) void _Write(uint16_t a,uint8_t d,int left) {
    uint8_t *p = writePage[a >> 8];
    if (__builtin_expect(p == NULL,0)) ATAWriteChip(a,d,left); else p[a & 0xFF] = d;
}

static inline __attribute__((always_inline)) uint8_t _Fetch(uint16_t a) {
    const uint8_t *p = fetchPage[a >> 8];
    return __builtin_expect(p == NULL,0) ? 0xFF : p[a & 0xFF];
}

#define M65_CPU                     cpu6502
#define M65_NAME(n)                 CPU##n##6502
#define M65_READ(a,left)            _Read(a,left)
#define M65_WRITE(a,d,left)         _Write(a,d,left)
#define M65_FETCH(a)                _Fetch(a)
#define M65_WRITE_RMW(a,o,d,left)   { if (writePage[(a) >> 8] == NULL) _Write(a,o,(left) + 1);_Write(a,d,left); }
#include "m65_execute.h"
