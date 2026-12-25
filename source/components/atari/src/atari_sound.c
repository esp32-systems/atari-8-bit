// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atari_sound.c
//      Purpose :   The Atari's sound : what it writes, with the times, played on core 1.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Core 0 queues each write to POKEY that changes the sound, with its time. Core 1 plays them, about 36ms behind the
//      machine, so each is done at its own time. That is what makes samples, played with the volume registers, work.
//      (From oric's oric_sound.c.)
//
//      The sound's clock and the machine's are not quite the same, so the cycles in each sample are changed a little to stay
//      the same time behind.
//

#include <stdlib.h>
#include "common_module.h"
#include "atari_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define EVENTS          (8192)                                                      // A power of 2
#define CLOCK           (1789773)                                                   // (PAL's is 1% slower, which the changing speed takes up.)
#define PLAY_BEHIND     (CLOCK / 1000 * 36)                                         // Cycles. More than a frame and a block
#define PLAY_MOST       (CLOCK / 1000 * 120)                                        // Any more, and miss some out
#define LEVEL           (30000.0f)
#define SPEAKER_LEVEL   (0.15f)
#define SPEAKER         (0xFE)                                                      // Not POKEY's registers
#define RESET           (0xFF)

typedef struct { uint32_t time;uint8_t reg,d; } EVENT;

static EVENT *events;
static uint32_t in = 0,out = 0;
static bool lost = false;                                                           // The queue was full
static uint32_t machineTime = 0;                                                    // Which core 1 looks at

static POKEYSOUND pokey;                                                            // Core 1's
static bool isSpeakerOn = false;
static uint32_t cyclesPerSample,playTime = 0,playPart = 0;                          // cyclesPerSample is x 65536
static float steady = 0.0f;

#define GET(v)          __atomic_load_n(&(v),__ATOMIC_ACQUIRE)
#define SET(v,n)        __atomic_store_n(&(v),n,__ATOMIC_RELEASE)

bool AUDInitialise(int sampleRate) {
    #ifdef RUNTIME
    events = malloc(sizeof(EVENT) * EVENTS);
    #else
    events = heap_caps_malloc(sizeof(EVENT) * EVENTS,MALLOC_CAP_SPIRAM);
    #endif
    cyclesPerSample = (uint32_t)(65536.0 * CLOCK / sampleRate + 0.5);
    POKSoundReset(&pokey);
    return events != NULL;
}

void KEEPINRAM(AUDWrite)(int reg,uint8_t d,int64_t now) {
    if (events == NULL) return;
    if (in - GET(out) >= EVENTS) { SET(lost,true);return; }
    events[in % EVENTS] = (EVENT){ (uint32_t)now,reg,d };
    SET(in,in + 1);
}

void AUDSpeaker(bool isOn,int64_t now) {
    static bool was = false;
    if (isOn != was) AUDWrite(SPEAKER,isOn,now);
    was = isOn;
}

void AUDReset(int64_t now) { AUDWrite(RESET,0,now);SET(machineTime,(uint32_t)now); }
void AUDAdvance(int64_t now) { SET(machineTime,(uint32_t)now); }

// *******************************************************************************************
//
//                                      Core 1 : the sound
//
// *******************************************************************************************

static inline void _Events(uint32_t until) {
    while (out != GET(in) && (int32_t)(events[out % EVENTS].time - until) <= 0) {
        const EVENT *e = &events[out % EVENTS];
        if (e->reg == RESET) POKSoundReset(&pokey);
        else if (e->reg == SPEAKER) isSpeakerOn = e->d != 0;
        else POKSoundWrite(&pokey,e->reg,e->d);
        SET(out,out + 1);
    }
}

static void _Make(int16_t *stereo,int frames,uint32_t step,uint32_t until) {
    for (;frames > 0;frames--) {
        playPart += step;
        const uint32_t cycles = playPart >> 16;
        playPart &= 0xFFFF;
        if ((int32_t)(until - playTime) > (int32_t)cycles) playTime += cycles;      // (Stopped : the same sound goes on.)
        _Events(playTime);
        const float y = (POKSoundRun(&pokey,cycles) + (isSpeakerOn ? SPEAKER_LEVEL : 0.0f)) * LEVEL;
        steady += (y - steady) * 0.0005f;                                           // Nothing below about 4Hz
        const float x = y - steady;
        const int16_t s = (x > 32767.0f) ? 32767 : (x < -32768.0f) ? -32768 : (int16_t)x;
        *stereo++ = s;*stereo++ = s;
    }
}

void AUDFill(int16_t *stereo,int frames) {
    static float average = PLAY_BEHIND;
    const uint32_t now = GET(machineTime);
    int32_t behind = (int32_t)(now - playTime);
    if (GET(lost)) {                                                                // Start again, from what was written.
        SET(lost,false);
        SET(out,GET(in));
        for (int r = 0;r <= POK_AUDCTL;r++) POKSoundWrite(&pokey,r,atari.pokey.reg[r]);
    }
    if (behind > PLAY_MOST || behind < 0) {                                         // Faster than real, or restarted
        playTime = now - PLAY_BEHIND;
        _Events(playTime);
        behind = PLAY_BEHIND;average = PLAY_BEHIND;
    }
    average += ((float)behind - average) * 0.02f;
    float change = (average - PLAY_BEHIND) * (0.015f / (PLAY_BEHIND / 2));
    change = (change > 0.015f) ? 0.015f : (change < -0.015f) ? -0.015f : change;
    _Make(stereo,frames,(uint32_t)((float)cyclesPerSample * (1.0f + change)),now);
}
