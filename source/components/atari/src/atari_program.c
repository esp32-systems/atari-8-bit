// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atari_program.c
//      Purpose :   Programs, which are loaded as DOS would, and cartridges.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A program is a file of parts : the first and last addresses of each, then what goes there. DOS calls INITAD after any
//      part that sets it, and RUNAD at the end. When the OS tries to start from drive 1, this does what DOS would instead. A
//      routine that it calls comes back to a JAM instruction at the bottom of the stack, and it goes on from there.
//
//      A cartridge is 8K at $A000, or 16K from $8000. Larger ones are in banks, changed by using an address at $D500-$D5FF. A .car
//      file's header says which kind it is.
//

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "common_module.h"
#include "storage_module.h"
#include "atari_machine.h"

#define PROGRAM_MOST    (4 * 1024 * 1024)
#define RUNAD           (0x02E0)                                                    // Where a program starts,
#define INITAD          (0x02E2)                                                    // and what to call after each part
#define JAM             (0x02)
#define CAR_HEADER      (16)
#define HALF            (0x2000)

#define BOOT            (0x09)                                                      // The OS's : it has started from a disk,
#define DOSVEC          (0x0A)                                                      // what DOS and BASIC's DOS go to,
#define DOSINI          (0x0C)                                                      // and what RESET calls.
#define COLDST          (0x0244)                                                    // Not 0 : RESET starts from the beginning

typedef enum { NOTHING,PROGRAM,PLAIN,OSS,OSS_OLD,XEGS,WILLIAMS,ATARIMAX } KIND;

static char where[FS_MAXFILENAMESIZE+1] = "";
static uint8_t *data = NULL;
static int size = 0,at = 0,banks = 0;
static KIND kind = NOTHING;
static bool isLoading = false;

const char *PRGWhere(void) { return where; }
bool PRGIsProgram(void) { return kind == PROGRAM; }

static int _Word(int from) { return (from + 1 < size) ? data[from] | (data[from + 1] << 8) : -1; }

// *******************************************************************************************
//
//                                          The file
//
// *******************************************************************************************

/**
 * @brief      What sort a .car file says it is. Not all that there are.
 */
static KIND _CartridgeKind(int type) {
    switch (type) {
        case 1: case 2:                 return PLAIN;
        case 3: case 45:                return OSS_OLD;
        case 15:                        return OSS;
        case 8: case 22:                return WILLIAMS;
        case 12: case 13: case 14: case 23: case 24: case 25:   return XEGS;
        case 41: case 42:               return ATARIMAX;
    }
    return NOTHING;
}

bool PRGInsertData(const char *name,uint8_t *new,int newSize) {
    KIND newKind = NOTHING;
    if (newSize > CAR_HEADER && memcmp(new,"CART",4) == 0) {
        newKind = _CartridgeKind(new[7]);
        newSize -= CAR_HEADER;memmove(new,new + CAR_HEADER,newSize);
    } else if (newSize > 6 && new[0] == 0xFF && new[1] == 0xFF) newKind = PROGRAM;
    else if (newSize == HALF || newSize == HALF * 2) newKind = PLAIN;
    if (newKind == NOTHING) { LOG("%s isn't a program or cartridge that this knows",name);free(new);return false; }
    free(data);
    data = new;size = newSize;kind = newKind;banks = size / HALF;
    snprintf(where,sizeof(where),"%s",name);
    return true;
}

bool PRGInsert(const char *name) {
    if (name[0] == '\0') { free(data);data = NULL;size = 0;kind = NOTHING;where[0] = '\0';return true; }
    const int32_t h = STGIsAvailable() ? FSOpen((char *)name) : -1;
    if (h < 0) return false;
    const int32_t newSize = FSSize(h);
    uint8_t *new = (newSize > 0 && newSize <= PROGRAM_MOST) ? malloc(newSize) : NULL;
    const bool ok = new != NULL && FSRead(h,new,newSize) == newSize;
    FSClose(h);
    if (!ok) { free(new);return false; }
    return PRGInsertData(name,new,newSize);
}

// *******************************************************************************************
//
//                                         Cartridges
//
// *******************************************************************************************

static void _Bank(int low,int high) {                                               // In 8Ks. -1 for none
    MEMSetCartridge((low < 0) ? NULL : data + low % banks * HALF,(high < 0) ? NULL : data + high % banks * HALF);
}

/**
 * @brief      An OSS cartridge is 16K in four parts of 4K. The last is always at $B000.
 */
static void _OSS(int part) {
    static uint8_t *made = NULL;
    if (made == NULL) made = malloc(HALF);
    if (made == NULL || part < 0) { MEMSetCartridge(NULL,NULL);return; }
    const int last = (kind == OSS) ? 0 : 3;
    memcpy(made,data + part * 0x1000,0x1000);memcpy(made + 0x1000,data + last * 0x1000,0x1000);
    MEMSetCartridge(NULL,made);
}

void PRGReset(void) {
    isLoading = false;
    switch (kind) {
        case PLAIN:     if (banks == 1) _Bank(-1,0); else _Bank(0,1);break;
        case OSS:       _OSS(1);break;
        case OSS_OLD:   _OSS(0);break;
        case XEGS:      _Bank(0,banks - 1);break;
        case WILLIAMS:  _Bank(-1,0);break;
        case ATARIMAX:  _Bank(-1,(size == 0x20000) ? 0 : 127);break;
        default:        MEMSetCartridge(NULL,NULL);break;
    }
    MEMSetTrap(DSKGetFast() || kind == PROGRAM);
}

bool PRGAccess(uint8_t a,uint8_t d,bool isWrite) {
    switch (kind) {
        case XEGS:      if (isWrite) _Bank(d & (banks - 1),banks - 1);break;
        case WILLIAMS:  _Bank(-1,(a & 8) ? -1 : a & 7);break;
        case ATARIMAX:  if (size == 0x20000) _Bank(-1,(a < 16) ? a : -1); else _Bank(-1,(a & 0x80) ? -1 : a & 0x7F);break;
        case OSS:       { static const int8_t part[4] = { 1,3,-1,2 };_OSS(part[((a & 8) >> 2) | (a & 1)]);break; }
        case OSS_OLD:   {
            static const int8_t part[16] = { 0,0,-1,1,2,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1 };
            _OSS(part[a & 15]);break;
        }
        default:        return false;
    }
    return true;
}

// *******************************************************************************************
//
//                                         Programs
//
// *******************************************************************************************

static void _Call(uint16_t address) {                                               // And come back to the trap
    atariMemory.ram[ATARI_TRAP] = JAM;
    atariMemory.ram[0x100 + cpu6502.s] = (ATARI_TRAP - 1) >> 8;cpu6502.s--;
    atariMemory.ram[0x100 + cpu6502.s] = (ATARI_TRAP - 1) & 0xFF;cpu6502.s--;
    cpu6502.pc = address;
}

/**
 * @brief      Load parts, until there is something to call, or that was all.
 */
void PRGGoOn(void) {
    if (!isLoading) { _Call(MEMPeek(DOSVEC) | (MEMPeek(DOSVEC + 1) << 8));return; } // The program has come back.
    while (at < size) {
        int first = _Word(at);
        if (first == 0xFFFF) { at += 2;first = _Word(at); }
        const int last = _Word(at + 2);
        at += 4;
        if (first < 0 || last < first) break;
        for (int a = first;a <= last && at < size;a++) MEMPoke(a,data[at++]);
        const uint16_t call = MEMPeek(INITAD) | (MEMPeek(INITAD + 1) << 8);
        if (call != 0) { MEMPoke(INITAD,0);MEMPoke(INITAD + 1,0);_Call(call);return; }
    }
    isLoading = false;
    const uint16_t run = MEMPeek(RUNAD) | (MEMPeek(RUNAD + 1) << 8);
    const int start = _Word(0) == 0xFFFF ? _Word(2) : _Word(0);
    _Call((run != 0) ? run : start);                                                // (Without one, it is where the first part is.)
}

void PRGStart(void) {
    at = 0;isLoading = true;
    for (int a = RUNAD;a < RUNAD + 4;a++) MEMPoke(a,0);
    MEMPoke(BOOT,1);MEMPoke(COLDST,0);
    MEMPoke(DOSVEC,0x77);MEMPoke(DOSVEC + 1,0xE4);                                  // COLDSV : it starts again
    MEMPoke(DOSINI,ATAGetModelInfo(atari.model)->isXL ? 0xC0 : 0xC0);MEMPoke(DOSINI + 1,0xE4); // An RTS, in the OS
    cpu6502.s = 0xFF;cpu6502.p &= ~(M65_P_D | M65_P_I);
    PRGGoOn();
}
