// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      gtia.c
//      Purpose :   The GTIA : colours, players and missiles, priorities, collisions, and the console keys.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It is drawn as it goes : before a register is changed, or a collision is read, GTIRun() draws up to the colour clock
//      that the line has got to. So changes in the middle of a line are in the right place.
//
//      ANTIC's line is a byte for each colour clock (228 of them). Players and missiles are put in another line like it, a bit
//      for each, when the line gets to where they start. Only where there are any does it look at priorities and collisions.
//
//      Collisions aren't worked out as it draws. It notes which mixes of players and missiles it has seen, and what was under
//      them. They are put together when one is read.
//
//      The priorities are the logic in Atari's own description of the chip.
//

#include <string.h>
#include "common_module.h"
#include "gtia_module.h"

#define FIFTH_PLAYER    (0x10)                                                      // PRIOR
#define MANY_COLOURS    (0x20)
#define MODES           (0xC0)
#define PLAYERS_ON      (0x02)                                                      // GRACTL
#define MISSILES_ON     (0x01)
#define TRIGGERS_KEPT   (0x04)
#define OVER_NONE       (0x80)                                                      // seen : it has been drawn at all
#define BACKGROUND      (4)

void GTIReset(GTIA *g,bool isPAL) {
    memset(g,0,sizeof(*g));
    g->isPAL = isPAL;g->consoleKeys = 7;
    memset(g->trigger,1,sizeof(g->trigger));
}

// *******************************************************************************************
//
//                                        Its colours
//
// *******************************************************************************************

/**
 * @brief      The colour where players are. Where priorities clash, or none is right, it is black or two at once, as the
 *             chip's logic has it.
 *
 * @param[in]  field    PF_NONE to PF_3
 * @param[in]  players  A bit for each
 */
static uint8_t KEEPINRAM(_Mix)(const GTIA *g,int field,int players) {
    const int pri = g->prior & 15;
    const bool pri0 = pri & 1,pri1 = pri & 2,pri2 = pri & 4,pri3 = pri & 8,isMany = (g->prior & MANY_COLOURS) != 0;
    const bool p0 = players & 1,p1 = players & 2,p2 = players & 4,p3 = players & 8,p01 = p0 || p1,p23 = p2 || p3;
    const bool f01 = field == PF_0 || field == PF_1,f23 = field == PF_2 || field == PF_3;
    uint8_t c = 0;
    if (!(f01 && (pri2 || pri3)) && !(pri2 && f23)) {
        if (p0) c |= g->playerColour[0];
        if (p1 && (!p0 || isMany)) c |= g->playerColour[1];
    }
    if (!p01 && !(f23 && (pri1 || pri2)) && !(f01 && !pri0)) {
        if (p2) c |= g->playerColour[2];
        if (p3 && (!p2 || isMany)) c |= g->playerColour[3];
    }
    if (f01 && !(p23 && pri0) && !(p01 && (pri0 || pri1))) c |= g->colour[field - PF_0];
    if (f23 && !(p23 && (pri0 || pri3)) && !(p01 && !pri2)) c |= g->colour[field - PF_0];
    if (!p01 && !p23 && field == PF_NONE) c |= g->colour[BACKGROUND];
    return c;
}

static inline int _Players(const GTIA *g,uint8_t objects,int *field) {
    if (!(g->prior & FIFTH_PLAYER)) return (objects | (objects >> 4)) & 15;
    if (objects & 0xF0) *field = PF_3;                                              // The missiles are a fifth player, of PF3's colour.
    return objects & 15;
}

/**
 * @brief      PRIOR's three modes : a pixel is two colour clocks of high resolution, which is a number from 0 to 15.
 */
static void _DrawModes(GTIA *g,int from,int to) {
    static const uint8_t registers[16] = { 0,1,2,3,PF_0,PF_1,PF_2,PF_3,8,8,8,8,PF_0,PF_1,PF_2,PF_3 };
    const int mode = g->prior >> 6;
    uint8_t *out = g->pixels + (from - GTI_FIRST) * 2;
    for (int x = from;x < to;x++) {
        const int at = ((mode == 2) ? x - 1 : x) & ~1;                              // (The middle one is a colour clock later.)
        const uint8_t a = g->field[at],b = g->field[at + 1];
        const int n = ((a >= PF_HIGH) ? (a & 3) << 2 : 0) | ((b >= PF_HIGH) ? b & 3 : 0);
        const uint8_t objects = g->objects[x];
        int field = PF_NONE;
        uint8_t c;
        if (mode == 1) c = g->colour[BACKGROUND] | n;
        else if (mode == 3) c = (n == 0) ? g->colour[BACKGROUND] & 0xF0 : g->colour[BACKGROUND] | (n << 4);
        else if (n < 4) c = g->playerColour[n];
        else if (n >= 8 && n < 12) c = g->colour[BACKGROUND];
        else { field = registers[n];c = g->colour[field - PF_0]; }
        if (objects != 0) {
            g->seen[objects] |= OVER_NONE | ((field == PF_NONE) ? 0 : 1 << (field - PF_0));g->isBusy = true;
            const int players = _Players(g,objects,&field);
            if (players != 0 || field != PF_NONE) c = _Mix(g,field,players);
        }
        *out++ = c;*out++ = c;
    }
}

/**
 * @brief      High resolution as an NTSC television shows it. A dot alone is half a colour clock, so it has a colour, which is
 *             the opposite one for the other half. Two together are white.
 *
 * @param[in]  field  Two dots, with those each side of them
 */
static void KEEPINRAM(_DrawArtifacts)(const GTIA *g,const uint8_t *field,uint8_t *out,uint8_t off,uint8_t on) {
    static const uint8_t hues[2] = { 0x10,0x90 };                                   // Orange and blue (MAME has them this way round)
    const bool before = field[-1] >= PF_HIGH && (field[-1] & 1),after = field[1] >= PF_HIGH && (field[1] & 2);
    const bool left = field[0] & 2,right = field[0] & 1;
    const uint8_t light = (((off & 15) + (on & 15)) >> 1) & 0x0E;
    const uint8_t even = hues[g->artifacts == 2] | light,odd = hues[g->artifacts != 2] | light;
    out[0] = left ? ((before || right) ? on : even) : (before && right) ? odd : off;
    out[1] = right ? ((left || after) ? on : odd) : (left && after) ? even : off;
}

/**
 * @brief      Four colour clocks with no players, as eight pixels.
 */
static inline void _DrawFour(uint32_t field,const uint8_t *colours,uint8_t off,uint8_t on,uint32_t *out) {
    for (int i = 0;i < 2;i++,field >>= 16) {
        const uint32_t a = field & 0xFF,b = (field >> 8) & 0xFF;
        if (((a | b) & PF_HIGH) == 0) { out[i] = colours[a] * 0x0101u | (colours[b] * 0x0101u) << 16;continue; }
        const uint32_t left = (a < PF_HIGH) ? colours[a] * 0x0101u : ((a & 2) ? on : off) | (uint32_t)((a & 1) ? on : off) << 8;
        const uint32_t right = (b < PF_HIGH) ? colours[b] * 0x0101u : ((b & 2) ? on : off) | (uint32_t)((b & 1) ? on : off) << 8;
        out[i] = left | right << 16;
    }
}

static void KEEPINRAM(_Draw)(GTIA *g,int from,int to) {
    if (g->prior & MODES) { _DrawModes(g,from,to);return; }
    uint8_t *out = g->pixels + (from - GTI_FIRST) * 2;
    const uint8_t colours[5] = { g->colour[BACKGROUND],g->colour[0],g->colour[1],g->colour[2],g->colour[3] };
    const uint8_t off = g->colour[2],on = (off & 0xF0) | (g->colour[1] & 0x0F);     // High resolution is PF2's colour, or that with PF1's brightness.
    int lastKey = -1;
    uint8_t mixed = 0;
    uint32_t last = UINT32_MAX,eight[2] = { 0,0 };                                  // The last four, as they are often the same
    for (int x = from;x < to;x++,out += 2) {
        if ((x & 3) == 0 && x + 4 <= to && g->artifacts == 0 && (!g->hasObjects || *(const uint32_t *)(g->objects + x) == 0)) {
            const uint32_t four = *(const uint32_t *)(g->field + x);
            if (four != last) { _DrawFour(four,colours,off,on,eight);last = four; }
            ((uint32_t *)out)[0] = eight[0];((uint32_t *)out)[1] = eight[1];
            x += 3;out += 6;
            continue;
        }
        const uint8_t f = g->field[x],o = g->hasObjects ? g->objects[x] : 0;
        if (o == 0) {
            if (f < PF_HIGH) out[0] = out[1] = colours[f];
            else if (g->artifacts != 0) _DrawArtifacts(g,g->field + x,out,off,on);
            else { out[0] = (f & 2) ? on : off;out[1] = (f & 1) ? on : off; }
            continue;
        }
        const bool isHigh = f >= PF_HIGH;
        g->seen[o] |= OVER_NONE | (isHigh ? ((f & 3) ? 1 << (PF_2 - PF_0) : 0) : (f == PF_NONE) ? 0 : 1 << (f - PF_0));
        g->isBusy = true;
        const int key = (o << 4) | (isHigh ? PF_2 : f);
        if (key != lastKey) {
            int under = isHigh ? PF_2 : f;
            const int players = _Players(g,o,&under);
            mixed = _Mix(g,under,players);lastKey = key;
        }
        out[0] = out[1] = mixed;
        if (f & 2 && isHigh) out[0] = (mixed & 0xF0) | (g->colour[1] & 0x0F);
        if (f & 1 && isHigh) out[1] = (mixed & 0xF0) | (g->colour[1] & 0x0F);
    }
}

// *******************************************************************************************
//
//                                         A line
//
// *******************************************************************************************

void KEEPINRAM(GTIStartLine)(GTIA *g,const uint8_t *field) {
    g->field = field;g->at = 0;
    if (g->hasObjects) { memset(g->objects,0,sizeof(g->objects));g->hasObjects = false; }
}

static void KEEPINRAM(_AddObject)(GTIA *g,int at,int width,uint8_t bits,int size,uint8_t mark) {
    static const uint8_t times[4] = { 1,2,1,4 };
    uint8_t *to = g->objects + at;
    g->hasObjects = true;
    for (int bit = 1 << (width - 1);bit != 0;bit >>= 1)
        for (int i = times[size];i > 0;i--,to++) if (bits & bit) *to |= mark;
}

bool KEEPINRAM(GTIIsPlain)(const GTIA *g) {
    if (g->at != 0 || g->hasObjects) return false;
    for (int i = 0;i < GTI_PLAYERS;i++) if ((g->player[i] != 0 && g->playerAt[i] < GTI_LINE) || (((g->missile >> (i * 2)) & 3) && g->missileAt[i] < GTI_LINE)) return false;
    return true;
}

/**
 * @brief      Draw up to a colour clock. An object starts when the line gets to where it is, and then goes on by itself. So one
 *             that is moved in the line can be seen twice.
 */
void KEEPINRAM(GTIRun)(GTIA *g,int clock) {
    if (clock > GTI_LINE) clock = GTI_LINE;
    if (g->field == NULL || clock <= g->at) return;
    const int from = g->at;
    g->at = clock;
    for (int i = 0;i < GTI_PLAYERS;i++) {
        const uint8_t missile = (g->missile >> (i * 2)) & 3;
        if (g->player[i] != 0 && g->playerAt[i] >= from && g->playerAt[i] < clock) _AddObject(g,g->playerAt[i],8,g->player[i],g->playerSize[i],1 << i);
        if (missile != 0 && g->missileAt[i] >= from && g->missileAt[i] < clock) _AddObject(g,g->missileAt[i],2,missile,(g->missileSize >> (i * 2)) & 3,16 << i);
    }
    const int first = (from < GTI_FIRST) ? GTI_FIRST : from,last = (clock > GTI_FIRST + GTI_CLOCKS) ? GTI_FIRST + GTI_CLOCKS : clock;
    if (first < last) _Draw(g,first,last);
}

void KEEPINRAM(GTISetPlayer)(GTIA *g,int n,uint8_t d,int line) {
    if ((g->gractl & PLAYERS_ON) && ((line & 1) || !(g->vdelay & (0x10 << n)))) g->player[n] = d;
}

void KEEPINRAM(GTISetMissiles)(GTIA *g,uint8_t d,int line) {
    if (!(g->gractl & MISSILES_ON)) return;
    static const uint8_t bits[16] = { 0x00,0x03,0x0C,0x0F,0x30,0x33,0x3C,0x3F,0xC0,0xC3,0xCC,0xCF,0xF0,0xF3,0xFC,0xFF };
    const uint8_t late = (line & 1) ? 0 : bits[g->vdelay & 15];                     // These wait for the next line.
    g->missile = (g->missile & late) | (d & ~late);
}

// *******************************************************************************************
//
//                                       The registers
//
// *******************************************************************************************

/**
 * @brief      The collisions : 0-3 missiles with the playfield, 4-7 players with it, 8-11 missiles with players, 12-15 players
 *             with each other.
 */
static uint8_t _Collision(const GTIA *g,int reg) {
    const int n = reg & 3,mark = ((reg & 4) ? 1 : 16) << n;
    uint8_t result = 0;
    if (!g->isBusy) return 0;
    for (int o = mark;o < 256;o++) {
        if (!(o & mark) || !g->seen[o]) continue;
        result |= ((reg & 8) ? o : g->seen[o]) & 15;
    }
    return (reg >= 12) ? result & ~(1 << n) : result;
}

uint8_t GTIRead(GTIA *g,int reg) {
    if (reg < 16) return _Collision(g,reg);
    if (reg < 20) return g->trigger[reg - 16];
    if (reg == 20) return g->isPAL ? 0x01 : 0x0F;
    if (reg == 31) return g->consoleKeys & ~g->speaker & 7;
    return 0x0F;
}

void KEEPINRAM(GTIWrite)(GTIA *g,int reg,uint8_t d) {
    switch (reg) {
        case 0 ... 3:       g->playerAt[reg] = d;break;
        case 4 ... 7:       g->missileAt[reg - 4] = d;break;
        case 8 ... 11:      g->playerSize[reg - 8] = d & 3;break;
        case 12:            g->missileSize = d;break;
        case 13 ... 16:     g->player[reg - 13] = d;break;
        case 17:            g->missile = d;break;
        case 18 ... 21:     g->playerColour[reg - 18] = d & 0xFE;break;
        case 22 ... 26:     g->colour[reg - 22] = d & 0xFE;break;
        case 27:            g->prior = d;break;
        case 28:            g->vdelay = d;break;
        case 29:            g->gractl = d;break;
        case 30:            memset(g->seen,0,sizeof(g->seen));g->isBusy = false;break;
        case 31:            g->speaker = d & 0x0F;break;
    }
}
