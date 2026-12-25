// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      pokey_sound.c
//      Purpose :   POKEY : its noise, and its sound.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Each channel is a timer. When it reaches zero its output changes over (a tone), or becomes the next bit of a noise. The
//      noises run all the time, a bit a cycle, so what is heard depends on how the timer's period and the noise's length fit.
//
//      The level is averaged over the cycles of each sample. A channel too quick to be heard is taken as half on.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "pokey_module.h"
#include "pokey_module_local.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define VOLUME          (0x0F)                                                      // AUDC
#define VOLUME_ONLY     (0x10)
#define TONE            (0x20)
#define SHORT_NOISE     (0x40)
#define NO_GATE         (0x80)
#define FASTEST         (40)                                                        // Cycles. Quicker than this is only heard as a steady level.

uint8_t *pokNoise17,*pokNoise9;
uint8_t pokNoise4[15],pokNoise5[31];

/**
 * @brief      The noises are shift registers, whose new bit is made from two of the others.
 */
static void _MakeNoise(uint8_t *to,int length,int bits,int tap) {
    uint32_t r = (1 << bits) - 1;
    for (int i = 0;i < length;i++) {
        to[i] = r & 1;
        r = (r >> 1) | (((r ^ (r >> tap)) & 1) << (bits - 1));
    }
}

bool POKInitialise(void) {
    #ifdef RUNTIME
    pokNoise17 = malloc(POK_LONG + POK_SHORT + 16);
    #else
    pokNoise17 = heap_caps_malloc(POK_LONG + POK_SHORT + 16,MALLOC_CAP_SPIRAM);
    #endif
    if (pokNoise17 == NULL) return false;
    pokNoise9 = pokNoise17 + POK_LONG + 8;
    _MakeNoise(pokNoise17,POK_LONG,17,5);memcpy(pokNoise17 + POK_LONG,pokNoise17,8);
    _MakeNoise(pokNoise9,POK_SHORT,9,4);memcpy(pokNoise9 + POK_SHORT,pokNoise9,8);
    _MakeNoise(pokNoise4,15,4,1);
    _MakeNoise(pokNoise5,31,5,2);
    return true;
}

uint8_t POKNoise(int64_t time,bool isShort) {
    const uint8_t *from = isShort ? pokNoise9 + time % POK_SHORT : pokNoise17 + time % POK_LONG;
    uint8_t d = 0;
    for (int i = 0;i < 8;i++) d |= from[i] << i;
    return d;
}

// *******************************************************************************************
//
//                                          The sound
//
// *******************************************************************************************

void POKSoundReset(POKEYSOUND *s) {
    memset(s,0,sizeof(*s));
    for (int i = 0;i < POK_CHANNELS;i++) s->left[i] = POKPeriod(s->reg,i);
}

void POKSoundWrite(POKEYSOUND *s,int reg,uint8_t d) {
    s->reg[reg] = d;
    if (reg == POK_AUDCTL) {
        for (int i = 0;i < POK_CHANNELS;i++) { const uint32_t period = POKPeriod(s->reg,i);if (s->left[i] > period) s->left[i] = period; }
    }
    if (reg == POK_STIMER) for (int i = 0;i < POK_CHANNELS;i++) s->left[i] = POKPeriod(s->reg,i);
}

/**
 * @brief      A channel's timer has reached zero : its output may change.
 */
static inline void _Clock(POKEYSOUND *s,int channel,uint32_t time) {
    const uint8_t c = s->reg[channel * 2 + 1];
    if (!(c & NO_GATE) && !pokNoise5[time % 31]) return;
    if (c & TONE) s->out[channel] ^= 1;
    else if (c & SHORT_NOISE) s->out[channel] = pokNoise4[time % 15];
    else s->out[channel] = (s->reg[POK_AUDCTL] & 0x80) ? pokNoise9[time % POK_SHORT] : pokNoise17[time % POK_LONG];
}

float POKSoundRun(POKEYSOUND *s,int cycles) {
    static const uint8_t filters[2] = { 0x04,0x02 };                                // AUDCTL : 1 is filtered by 3, and 2 by 4.
    uint32_t period[POK_CHANNELS];
    bool isSteady[POK_CHANNELS];
    int total = 0;
    const uint8_t control = s->reg[POK_AUDCTL];
    for (int i = 0;i < POK_CHANNELS;i++) {
        const uint8_t c = s->reg[i * 2 + 1];
        period[i] = POKPeriod(s->reg,i);
        const bool isFiltered = (i < 2 && (control & filters[i])) || (i >= 2 && (control & filters[i - 2]));
        isSteady[i] = (c & VOLUME_ONLY) || (((c & VOLUME) == 0 || period[i] < FASTEST) && !isFiltered);
        if (isSteady[i]) total += ((c & VOLUME_ONLY) ? 2 : 1) * (c & VOLUME) * cycles; // (Twice : an ordinary one is on half the time.)
    }
    int left = cycles;
    while (left > 0) {
        uint32_t step = left;
        for (int i = 0;i < POK_CHANNELS;i++) if (!isSteady[i] && s->left[i] < step) step = s->left[i];
        for (int i = 0;i < POK_CHANNELS;i++) {
            if (isSteady[i]) continue;
            const uint8_t on = (i < 2 && (control & filters[i])) ? s->out[i] ^ s->latch[i] : s->out[i];
            total += on * 2 * (s->reg[i * 2 + 1] & VOLUME) * step;
        }
        left -= step;s->time += step;
        for (int i = 0;i < POK_CHANNELS;i++) {
            if (isSteady[i]) continue;
            s->left[i] -= step;
            if (s->left[i] != 0) continue;
            s->left[i] = period[i];
            _Clock(s,i,s->time);
            if (i >= 2 && (control & filters[i - 2])) s->latch[i - 2] = s->out[i - 2];
        }
    }
    return total / (2.0f * VOLUME * POK_CHANNELS * cycles);
}
