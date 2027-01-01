// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atari_machine.c
//      Purpose :   The Atari : its chips' addresses, interrupts, reset, and a frame.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A frame is 262 lines (312 for PAL) of 114 cycles. ANTIC does each line when it starts, and says which of its cycles
//      are left for the 6502. So the 6502 is counted in its own cycles, and they are turned into places in the line when it
//      uses a chip. It is run up to what happens next : the end of the line, an interrupt, or a byte on the serial port.
//
//      WSYNC stops it until near the end of the line, where the next is about to be drawn.
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "atari_machine.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define RATE_NTSC       (1789773)                                                   // Cycles a second
#define RATE_PAL        (1773447)
#define LINES_NTSC      (262)
#define LINES_PAL       (312)
#define DRAW_LATE       (2)                                                         // Colour clocks from the cycle a register is written in, to it being seen
#define XEGS_BASIC      (0x2000)                                                    // Where that is in its ROM
#define OPTION_FRAMES   (90)                                                        // How long it is held, to start without BASIC
#define TURBO_LEAST     (2)                                                         // Times as fast
#define TURBO_MOST      (64)

static const ATARIMODEL models[MODELS] = {
    { "130XE",64,true,true,true },{ "65XE",64,true,true,false },{ "800XL",64,true,true,false },{ "600XL",16,true,true,false },
    { "1200XL",64,true,false,false },{ "800",48,false,false,false },{ "400",16,false,false,false },{ "XEGS",64,true,true,false }
};

ATARI atari;
static ROMFILE roms[ATARI_ROMS];
static int wantsModel = MODEL_130XE;
static bool wantsPAL = false,hasBASIC = true,isPAL = false;
static int64_t lineStart = 0;
static int used = 0;                                                                // Of the 6502's cycles in this line. In turbo, there are rate for each
static int rate = 1,budget = 0;
static bool running = false;                                                        // The CPU is
static int artifacts = 0;                                                           // As GTIA has it
static bool isHalted = false;                                                       // By WSYNC
static int sinceReset = 0;                                                          // Frames
static int turboRate = TURBO_LEAST;
static bool turbo = false;

void ATASetModel(int model) { wantsModel = (model >= 0 && model < MODELS) ? model : MODEL_130XE; }
int ATAGetModel(void) { return wantsModel; }
const ATARIMODEL *KEEPINRAM(ATAGetModelInfo)(int model) { return &models[model]; }

/**
 * @brief      Only the ROMs of the model that is chosen have to be there. BASIC never does.
 *
 * @return     The names of those that aren't there, or "" if it can start
 */
const char *ATAMissingROMs(int model) {
    static char names[64];
    #define HAS(rom) (roms[rom].data != NULL)
    int needs[3] = { ROM_XL,-1,-1 };
    if (model == MODEL_400 || model == MODEL_800) {                                 // Either revision does, or PAL's.
        const bool hasOS = (HAS(ROM_B_LOW) && HAS(ROM_B_HIGH)) || (HAS(ROM_A_LOW) && HAS(ROM_A_HIGH)) || (HAS(ROM_PAL_LOW) && HAS(ROM_PAL_HIGH));
        needs[0] = ROM_MATHS;
        if (!hasOS) { needs[1] = ROM_B_LOW;needs[2] = ROM_B_HIGH; }
    }
    if (model == MODEL_1200XL) { needs[0] = ROM_1200_LOW;needs[1] = ROM_1200_HIGH; }
    if (model == MODEL_600XL && !HAS(ROM_XL)) needs[0] = ROM_600;                   // (These two can use the 800XL's.)
    if (model == MODEL_XEGS && !HAS(ROM_XL)) needs[0] = ROM_XEGS;
    names[0] = '\0';
    for (int i = 0;i < 3;i++) {
        if (needs[i] < 0 || HAS(needs[i])) continue;
        const int at = strlen(names);
        snprintf(names + at,sizeof(names) - at,"%s%s",(at == 0) ? "" : " ",roms[needs[i]].name);
    }
    return names;
}

void ATASetPAL(bool on) { wantsPAL = on; }
bool ATAIsPAL(void) { return wantsPAL; }
void ATASetBASIC(bool on) { hasBASIC = on; }
void ATASetArtifacts(int n) { artifacts = n;atari.gtia.artifacts = isPAL ? 0 : n; }       // (Only NTSC does it.)
int ATAGetArtifacts(void) { return artifacts; }
bool ATAHasBASIC(void) { return hasBASIC; }
int ATAClockRate(void) { return isPAL ? RATE_PAL : RATE_NTSC; }
int ATALine(void) { return atari.antic.line; }
void ATASetTurbo(bool on) { turbo = on; }
bool ATAGetTurbo(void) { return turbo; }

/**
 * @brief      After a frame : change turbo's speed for what is left of the time.
 *
 * @param[in]  taken  How long it took, in microseconds
 * @param[in]  most   How long it can
 */
void ATAAdjustTurbo(int taken,int most) {
    if (!turbo || taken <= 0) return;
    int better = turboRate * most / taken;
    if (better > turboRate + 1) better = turboRate + 1;                             // Slowly up, but straight down.
    turboRate = (better < TURBO_LEAST) ? TURBO_LEAST : (better > TURBO_MOST) ? TURBO_MOST : better;
}

// *******************************************************************************************
//
//                                            Time
//
// *******************************************************************************************

/**
 * @return     The cycle in the line of one of the 6502's. Past the end of the line, ANTIC's aren't known yet.
 */
static inline int _CycleOf(int n) {
    n /= rate;
    return (n < atari.antic.free) ? atari.antic.freeAt[n] : ANT_CYCLES + n - atari.antic.free;
}

/**
 * @return     The time of the last cycle of an instruction, that has left this many of what was asked for.
 */
static inline int _Cycle(int left) { return _CycleOf(running ? used + budget - left - 1 : used); }

int64_t KEEPINRAM(ATAClock)(void) { return lineStart + _CycleOf(used); }

static void KEEPINRAM(_CheckInterrupt)(void) { M65SetIRQ(&cpu6502,POKInterrupt(&atari.pokey) || PIAInterrupt(&atari.pia)); }

// *******************************************************************************************
//
//                                         The chips
//
// *******************************************************************************************

/**
 * @brief      The PIA's outputs may have changed.
 */
static void KEEPINRAM(_Outputs)(void) {
    if (models[atari.model].isXL) MEMSetPortB(PIAGetPins(&atari.pia,PIA_B));
    DSKSetCommand(!PIAGetC2(&atari.pia,PIA_B));
    TPESetMotor(!PIAGetC2(&atari.pia,PIA_A));
}

static void _Sent(uint8_t d,int64_t at,int bitCycles) {                              // To the recorder, or the drives
    if (TPEIsMoving() && PIAGetC2(&atari.pia,PIA_B)) TPESent(d,at,bitCycles); else DSKSent(d,at,bitCycles);
}

/**
 * @brief      Joysticks are read through the PIA, and their buttons through the GTIA.
 */
static void _Joysticks(void) {
    const bool isXL = models[atari.model].isXL;
    atari.pia.in[PIA_A] = (uint8_t)~((KEYGetPad(0) & 15) | ((KEYGetPad(1) & 15) << 4));
    atari.pia.in[PIA_B] = isXL ? 0xFF : (uint8_t)~((KEYGetPad(2) & 15) | ((KEYGetPad(3) & 15) << 4));
    for (int i = 0;i < (isXL ? 2 : 4);i++) GTISetTrigger(&atari.gtia,i,(KEYGetPad(i) & PAD_FIRE) != 0);
    if (isXL) { atari.gtia.trigger[2] = atari.model != MODEL_XEGS || hasBASIC;      // (The XEGS has a keyboard : without one it starts its game.)
        atari.gtia.trigger[3] = MEMHasCartridge(); } // (That one says if there is a cartridge.)
}

uint8_t KEEPINRAM(ATAReadChip)(uint16_t a,int left) {
    const int cycle = _Cycle(left);
    uint8_t d = 0xFF;
    switch (a >> 8) {
        case 0xD0:
            GTIRun(&atari.gtia,cycle * 2 + DRAW_LATE);
            return GTIRead(&atari.gtia,a & 31);
        case 0xD2:
            if ((a & 15) == 15) atari.pokey.isLineLow = TPEIsLow(lineStart + cycle);
            d = POKRead(&atari.pokey,a & 15,lineStart + cycle);break;
        case 0xD3:  d = PIARead(&atari.pia,a & 3);break;
        case 0xD4:  return ANTRead(&atari.antic,a & 15,cycle);
        case 0xD5:  PRGAccess(a & 0xFF,0,false);return 0xFF;
    }
    _CheckInterrupt();
    return d;
}

void KEEPINRAM(ATAWriteChip)(uint16_t a,uint8_t d,int left) {
    const int cycle = _Cycle(left);
    const int64_t now = lineStart + cycle;
    switch (a >> 8) {
        case 0xD0:
            GTIRun(&atari.gtia,cycle * 2 + DRAW_LATE);
            if ((a & 31) == 31) AUDSpeaker((d & 8) != 0,now);
            GTIWrite(&atari.gtia,a & 31,d);
            return;
        case 0xD2:
            POKWrite(&atari.pokey,a & 15,d,now);
            if ((a & 15) == POK_SKCTL && !(d & 3)) TPELoseByte(now);
            if ((a & 15) <= POK_STIMER) AUDWrite(a & 15,d,now);
            break;
        case 0xD3:  PIAWrite(&atari.pia,a & 3,d);_Outputs();break;
        case 0xD4:
            if ((a & 15) == 10) { isHalted = true;M65Stop(&cpu6502); } else ANTWrite(&atari.antic,a & 15,d);
            return;
        case 0xD5:  PRGAccess(a & 0xFF,d,true);return;
        default:    return;
    }
    _CheckInterrupt();
    M65Stop(&cpu6502);                                                              // What happens next may have changed.
}

// *******************************************************************************************
//
//                                          Running
//
// *******************************************************************************************

/**
 * @brief      Run the 6502 up to a cycle of this line. It can go a few past it.
 */
static void KEEPINRAM(_RunTo)(int cycle) {
    const ANTIC *a = &atari.antic;
    while (true) {
        if (isHalted) {                                                             // It goes on when the line gets to where WSYNC lets it.
            int n = used / rate;
            if (n >= a->free) return;                                               // (That is in the next line.)
            if (_CycleOf(used) >= ANT_SYNC_CYCLE) { used = a->free * rate;return; }
            if (cycle < ANT_SYNC_CYCLE) return;
            while (n < a->free && a->freeAt[n] < ANT_SYNC_CYCLE) n++;
            used = (n - 1) * rate;isHalted = false;                                 // It had done one more before it stopped.
        }
        const int at = _CycleOf(used);
        const int64_t now = lineStart + at;
        POKRun(&atari.pokey,now);DSKRun(now);TPERun(now);
        _CheckInterrupt();
        if (at >= cycle) return;
        int64_t next = lineStart + cycle;
        if (POKNext(&atari.pokey) < next) next = POKNext(&atari.pokey);
        if (DSKNext() < next) next = DSKNext();
        if (TPENext() < next) next = TPENext();
        const int to = (next <= now) ? at + 1 : (int)(next - lineStart);
        int n = used / rate;
        while (n < a->free && a->freeAt[n] < to) n++;
        budget = n * rate - used;
        if (budget <= 0) budget = 1;
        running = true;
        #ifdef CPU_DEBUGGER
        int done = DBGExecute(budget);
        #else
        int done = CPUExecute6502(budget);
        #endif
        running = false;
        if (__builtin_expect(cpu6502.jammed,0)) {                                   // (It is charged for them all.)
            const int left = cpu6502.jamLeft;
            if (DSKTrapped()) done -= left - 1;
        }
        if (done <= 0 && !COMAppRunning()) return;                                  // Closed, in the debugger
        ATAGetStatistics()->cycles += done;
        used += done;
    }
}

/**
 * @brief      The rest of a line's picture, once the 6502 has done all that it will to it. Most lines are the same as in the last
 *             frame. One with no players is known from what ANTIC sent and the colours, so then it needn't be made at all.
 */
static void KEEPINRAM(_Picture)(int line,bool draw) {
    enum { SIDE = 4 };                                                              // Artifact colours come from the dots each side.
    GTIA *g = &atari.gtia;
    if (GTIIsPlain(g)) {
        if (!draw) return;
        const uint8_t made[12] __attribute__((aligned(4))) = { g->colour[0],g->colour[1],g->colour[2],g->colour[3],g->colour[4],g->prior,
                                     g->playerColour[0],g->playerColour[1],g->playerColour[2],g->playerColour[3],g->artifacts };
        if (!VIDIsWanted(line,g->field + GTI_FIRST - SIDE,GTI_CLOCKS + SIDE * 2,made,sizeof(made))) return;
        GTIRun(g,GTI_LINE);
    } else {
        GTIRun(g,GTI_LINE);
        if (!draw || !VIDIsWanted(line,g->pixels,GTI_PIXELS,NULL,0)) return;
    }
    VIDLine(line,g->pixels);
}

/**
 * @brief      Run a frame.
 *
 * @param[in]  draw  Show it
 */
void KEEPINRAM(ATARunFrame)(bool draw) {
    ANTIC *a = &atari.antic;
    const int now = turbo ? turboRate : 1;
    KEYUpdate();_Joysticks();TPEUpdate();
    if (sinceReset < OPTION_FRAMES) {                                               // The XL's OS leaves BASIC out if OPTION is held.
        sinceReset++;
        if (models[atari.model].hasBASIC && ((!hasBASIC && atari.model != MODEL_XEGS) || PRGIsProgram() || TPEIsBooting())) atari.gtia.consoleKeys &= ~CONSOLE_OPTION;
    }
    for (int line = 0;line < a->lines;line++) {
        const int over = used - a->free * rate;                                     // The last instruction can go past the end of its line.
        const bool isPicture = ANTLine(a,line);
        used = (over > 0) ? over : 0;
        if (line == 0 && now != rate) { used = used / rate * now;rate = now; }
        if (a->hasMissiles) GTISetMissiles(&atari.gtia,a->missile,line);
        for (int i = 0;i < 4 && a->hasPlayers;i++) GTISetPlayer(&atari.gtia,i,a->player[i],line);
        GTIStartLine(&atari.gtia,isPicture ? a->field : NULL);
        const uint8_t why = (line == ANT_LAST_LINE) ? ANT_VBI : ANTIsLastRow(a) ? ANT_DLI : 0;
        if (why != 0) {
            _RunTo(ANT_NMI_CYCLE);
            a->nmist = why;
            if (a->nmien & why) M65NMI(&cpu6502);
        }
        _RunTo(ANT_CYCLES);
        if (isPicture) {
            _Picture(line - ANT_FIRST_LINE,draw);
        }
        lineStart += ANT_CYCLES;
    }
    AUDAdvance(lineStart);
    DSKUpdate();
}

/**
 * @brief      RESET is a key. On the XL and XE it resets everything. On the 400 and 800 it is an NMI.
 */
void ATAPressReset(void) {
    if (!models[atari.model].isXL) { atari.antic.nmist = ANT_RESET;M65NMI(&cpu6502);return; }
    ANTReset(&atari.antic,isPAL ? LINES_PAL : LINES_NTSC);PIAReset(&atari.pia);
    POKReset(&atari.pokey,lineStart);
    used = 0;isHalted = false;sinceReset = 0;
    _Joysticks();_Outputs();
    CPUReset6502();
}

void ATAReset(void) {
    atari.model = wantsModel;isPAL = wantsPAL;
    MEMReset();
    PIAReset(&atari.pia);
    ANTSetMemory(&atari.antic,MEMGetAnticPages());
    ANTReset(&atari.antic,isPAL ? LINES_PAL : LINES_NTSC);
    GTIReset(&atari.gtia,isPAL);ATASetArtifacts(artifacts);
    atari.pokey.sent = _Sent;
    POKReset(&atari.pokey,lineStart);
    AUDReset(lineStart);
    DSKReset();
    TPEReset();
    PRGReset();
    used = 0;isHalted = false;sinceReset = 0;
    _Joysticks();_Outputs();
    CPUReset6502();
    #ifdef CPU_DEBUGGER
    DBGAfterReset();
    #endif
    VIDSetPAL(isPAL);
    VIDRedraw();
}

bool ATAInitialise(void) { return MEMInitialise() && POKInitialise() && VIDInitialise(); }

/**
 * @brief      Give it its ROMs.
 *
 * @param[in]  files  They are in ATARIROM's order, and stay where they are
 */
void ATASetROMs(const ROMFILE *files) { memcpy(roms,files,sizeof(roms)); }
const uint8_t *ATAGetROM(int rom) {
    if (rom == ROM_BASIC_C && roms[rom].data == NULL && roms[ROM_XEGS].data != NULL) return roms[ROM_XEGS].data + XEGS_BASIC; // The XEGS's has it too.
    return roms[rom].data;
}
