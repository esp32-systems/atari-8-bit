// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      pokeytest.c
//      Purpose :   Tests POKEY : its timers, noises, serial port, keyboard and sound.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include <math.h>
#include "pokey_module.h"
#include "pokey_module_local.h"

#define CLOCK           (1789773.0)
static int failed = 0;
static void _Check(const char *what,bool ok) { printf("%-72s %s\n",what,ok ? "ok" : "WRONG");if (!ok) failed++; }

static uint8_t sent[8];
static int64_t sentAt[8];
static int sentCount = 0;
static void _Sent(uint8_t d,int64_t at,int bitCycles) { sentAt[sentCount] = at;sent[sentCount++] = d; }

static bool _Near(double a,double b) { return fabs(a - b) < b * 0.005; }

/**
 * @return     How often a sound goes up in a second. It is worked out every 10 cycles, for a quarter of a second.
 */
static double _Frequency(uint8_t f1,uint8_t f2,uint8_t c1,uint8_t c2,uint8_t control) {
    POKEYSOUND s;
    POKSoundReset(&s);
    POKSoundWrite(&s,8,control);
    POKSoundWrite(&s,0,f1);POKSoundWrite(&s,2,f2);POKSoundWrite(&s,1,c1);POKSoundWrite(&s,3,c2);
    double first = 0,last = 0;
    int ups = 0;
    bool was = true;
    for (int i = 0;i < (int)CLOCK / 40;i++) {
        const bool is = POKSoundRun(&s,10) > 0.05;
        if (is && !was) { if (ups++ == 0) first = i;last = i; }
        was = is;
    }
    return (ups < 2) ? 0 : (ups - 1) / ((last - first) * 10 / CLOCK);
}

int main(void) {
    POKEY p = { .sent = _Sent };
    _Check("It starts",POKInitialise());

    //
    //      Timers : (AUDF + 1) x 28 cycles, or 114, AUDF + 4 at full speed, and AUDF + 7 for two joined.
    //
    const struct { uint8_t control,f1,f2;int channel;uint32_t period; } periods[] = {
        { 0x00,9,0,0,280 },{ 0x01,9,0,0,1140 },{ 0x40,9,0,0,13 },{ 0x50,0x34,0x12,1,0x1234 + 7 },{ 0x10,0x34,0x12,1,(0x1234 + 1) * 28 }
    };
    bool ok = true;
    for (int i = 0;i < 5;i++) {
        uint8_t reg[16] = { periods[i].f1,0,periods[i].f2 };
        reg[8] = periods[i].control;
        ok = ok && POKPeriod(reg,periods[i].channel) == periods[i].period;
    }
    _Check("The timers' periods",ok);

    POKReset(&p,0);
    POKWrite(&p,POK_SKCTL,3,0);POKWrite(&p,0,9,0);POKWrite(&p,POK_STIMER,0,1000);POKWrite(&p,POK_IRQEN,POK_TIMER1,1000);
    POKRun(&p,1279);
    const bool early = POKInterrupt(&p);
    POKRun(&p,1280);
    _Check("Timer 1 interrupts after its period, and not before",!early && POKInterrupt(&p) && (POKRead(&p,POK_IRQEN,1280) & POK_TIMER1) == 0);
    POKWrite(&p,POK_IRQEN,0,1281);
    _Check("Turning it off ends it",!POKInterrupt(&p));

    //
    //      The noises have every number there is, once each.
    //
    static uint8_t seen[131072];
    memset(seen,0,sizeof(seen));
    int many = 0;
    uint32_t window = 0;
    for (int i = 0;i < POK_LONG + 16;i++) {
        window = (window >> 1) | (pokNoise17[i % POK_LONG] << 16);
        if (i >= 16 && !seen[window]) { seen[window] = 1;many++; }
    }
    _Check("The long noise is 131071 long, and doesn't repeat in that",many == POK_LONG);
    memset(seen,0,512);many = 0;window = 0;
    for (int i = 0;i < POK_SHORT + 8;i++) {
        window = (window >> 1) | (pokNoise9[i % POK_SHORT] << 8);
        if (i >= 8 && !seen[window]) { seen[window] = 1;many++; }
    }
    _Check("The short one is 511",many == POK_SHORT);
    POKWrite(&p,POK_SKCTL,0,2000);
    _Check("RANDOM is still while SKCTL holds it in reset",POKRead(&p,10,2100) == 0xFF && POKRead(&p,10,2200) == 0xFF);
    POKWrite(&p,POK_SKCTL,3,3000);
    _Check("and moves on a bit each cycle after",(POKRead(&p,10,3105) & 0x7F) == (POKRead(&p,10,3104) >> 1) && POKRead(&p,10,3104) != POKRead(&p,10,3150));

    //
    //      Sending at 19200, as the OS does : channels 3 and 4 joined, AUDF 40, so a bit is 94 cycles.
    //
    POKReset(&p,0);
    POKWrite(&p,POK_SKCTL,0x23,0);POKWrite(&p,POK_AUDCTL,0x28,0);POKWrite(&p,4,40,0);POKWrite(&p,6,0,0);
    _Check("A bit at 19200 is 94 cycles",POKBitCycles(&p) == 94);
    POKWrite(&p,POK_IRQEN,POK_CAN_SEND | POK_ALL_SENT,0);
    POKWrite(&p,POK_SEROUT,0x31,1000);
    _Check("The next can be written at once",(POKRead(&p,POK_IRQEN,1001) & POK_CAN_SEND) == 0);
    _Check("But it hasn't been sent",(POKRead(&p,POK_IRQEN,1001) & POK_ALL_SENT) != 0);
    POKWrite(&p,POK_SEROUT,0x52,1100);
    POKRun(&p,5000);
    _Check("Two go one after the other",sentCount == 2 && sent[0] == 0x31 && sent[1] == 0x52 && sentAt[0] == 1940 && sentAt[1] == 2880);
    _Check("and then all are sent",(POKRead(&p,POK_IRQEN,5000) & POK_ALL_SENT) == 0);

    POKWrite(&p,POK_SKREST,0,5000);POKWrite(&p,POK_IRQEN,POK_RECEIVED,5000);
    POKReceive(&p,0x41);
    const bool arrived = POKInterrupt(&p) && POKRead(&p,13,5001) == 0x41 && (POKRead(&p,15,5001) & 0x20);
    POKReceive(&p,0x43);
    _Check("A byte that comes is an interrupt. A second, unread, is an overrun",arrived && !(POKRead(&p,15,5002) & 0x20));

    POKWrite(&p,POK_IRQEN,POK_KEY,6000);
    POKKey(&p,0x3F,true);
    ok = POKInterrupt(&p) && POKRead(&p,9,6001) == 0x3F && (POKRead(&p,15,6001) & 0x0C) == 0;
    POKKey(&p,-1,false);
    _Check("A key is an interrupt, and is down until it is let go",ok && (POKRead(&p,15,6002) & 0x0C) == 0x0C);

    p.paddle[2] = 100;POKWrite(&p,POK_POTGO,0,10000);
    _Check("A paddle counts lines",POKRead(&p,2,10000 + 114 * 50) == 50 && (POKRead(&p,8,10000 + 114 * 50) & 4) &&
           POKRead(&p,2,10000 + 114 * 150) == 100 && !(POKRead(&p,8,10000 + 114 * 150) & 4));

    //
    //      A square wave is half a turn each period.
    //
    _Check("AUDF 121 is 262Hz",_Near(_Frequency(121,0,0xAA,0,0),CLOCK / 28 / 122 / 2));
    _Check("With the 15kHz clock, 64Hz",_Near(_Frequency(121,0,0xAA,0,1),CLOCK / 114 / 122 / 2));
    _Check("Joined, at full speed, 440Hz",_Near(_Frequency(0xEB,0x07,0,0xAA,0x50),CLOCK / (0x07EB + 7) / 2));
    POKEYSOUND s;
    POKSoundReset(&s);
    POKSoundWrite(&s,1,0x1F);
    const float all = POKSoundRun(&s,1000);
    POKSoundWrite(&s,1,0x18);
    _Check("Volume only is a steady level, for samples",fabsf(all - 0.25f) < 0.001f && fabsf(POKSoundRun(&s,1000) - 0.25f * 8 / 15) < 0.001f);
    printf("POKEY %s\n",failed ? "FAILED" : "passed");
    return failed != 0;
}
