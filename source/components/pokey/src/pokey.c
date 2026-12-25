// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      pokey.c
//      Purpose :   POKEY : the timers, keyboard, serial port, paddles, and random numbers.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Nothing is counted. Each timer has the time that it next reaches zero, and random numbers are worked out from how long
//      the chip has been running.
//
//      A new number in AUDF is used when the timer next starts again, as on the real one.
//
//      The serial port sends a byte at a time, in the time that it takes. sent() is told when it has gone. What comes in is
//      given to POKReceive(), when the last of its bits would have arrived.
//
//      The sound is in pokey_sound.c.
//

#include <string.h>
#include "common_module.h"
#include "pokey_module.h"
#include "pokey_module_local.h"

#define SKCTL_RUNNING   (0x03)                                                      // Both 0 : it is held in reset.
#define SKCTL_OUT_MODE  (0x70)
#define FAST_POTS       (0x04)
#define BITS            (10)                                                        // In a byte, with its start and stop

uint32_t POKPeriod(const uint8_t *reg,int channel) {
    static const uint8_t fast[4] = { 0x40,0,0x20,0 },joined[4] = { 0x10,0x10,0x08,0x08 };
    const uint8_t control = reg[POK_AUDCTL];
    const uint32_t base = (control & 0x01) ? 114 : 28;
    const bool isJoined = (control & joined[channel]) != 0;
    const int low = channel & 2;
    if (!isJoined) return (control & fast[channel]) ? reg[channel * 2] + 4 : (reg[channel * 2] + 1) * base;
    const uint32_t n = reg[low * 2] + reg[low * 2 + 2] * 256;
    if (channel == low) return (control & fast[low]) ? 256 : 256 * base;            // (The low half goes all the way round.)
    return (control & fast[low]) ? n + 7 : (n + 1) * base;
}

int POKBitCycles(const POKEY *p) {
    const int from = (p->reg[POK_SKCTL] & SKCTL_OUT_MODE) == 0x60 ? 1 : 3;          // Timer 2's or 4's
    return POKPeriod(p->reg,from) * 2;
}

void POKReset(POKEY *p,int64_t now) {
    void (*sent)(uint8_t,int64_t,int) = p->sent;
    memset(p,0,sizeof(*p));
    p->sent = sent;p->noiseFrom = now;p->paddlesFrom = now;
    p->toSend = p->sending = -1;p->sentAt = POK_NEVER;
    memset(p->paddle,228,sizeof(p->paddle));
    for (int i = 0;i < POK_CHANNELS;i++) p->timerAt[i] = now + POKPeriod(p->reg,i);
}

// *******************************************************************************************
//
//                                     Timers, and sending
//
// *******************************************************************************************

static const uint8_t timerBits[POK_CHANNELS] = { POK_TIMER1,POK_TIMER2,0,POK_TIMER4 };

static void _StartSending(POKEY *p,int64_t at) {
    p->sending = p->toSend;p->toSend = -1;
    p->sentAt = at + POKBitCycles(p) * BITS;
    if (p->irqEnabled & POK_CAN_SEND) p->irqWaiting |= POK_CAN_SEND;
}

void KEEPINRAM(POKRun)(POKEY *p,int64_t now) {
    for (int i = 0;i < POK_CHANNELS;i++) {
        if (p->timerAt[i] > now) continue;
        const uint32_t period = POKPeriod(p->reg,i);
        p->timerAt[i] += ((now - p->timerAt[i]) / period + 1) * period;
        p->irqWaiting |= timerBits[i] & p->irqEnabled;
    }
    while (p->sentAt <= now) {
        const uint8_t d = p->sending;
        const int64_t at = p->sentAt;
        p->sending = -1;p->sentAt = POK_NEVER;
        if (p->toSend >= 0) _StartSending(p,at);
        if (p->sent != NULL) p->sent(d,at,POKBitCycles(p));
    }
}

int64_t KEEPINRAM(POKNext)(const POKEY *p) {
    int64_t next = p->sentAt;
    for (int i = 0;i < POK_CHANNELS;i++)
        if ((p->irqEnabled & timerBits[i]) && !(p->irqWaiting & timerBits[i]) && p->timerAt[i] < next) next = p->timerAt[i];
    return next;
}

bool KEEPINRAM(POKInterrupt)(const POKEY *p) {
    return (p->irqWaiting & p->irqEnabled) != 0 || ((p->irqEnabled & POK_ALL_SENT) && p->sending < 0); // (That one isn't kept : it is how it is now.)
}

void POKReceive(POKEY *p,uint8_t d) {
    if (p->irqWaiting & POK_RECEIVED) p->isOverrun = true;
    p->serialIn = d;
    p->irqWaiting |= POK_RECEIVED & p->irqEnabled;
}

// *******************************************************************************************
//
//                                       The keyboard
//
// *******************************************************************************************

void POKKey(POKEY *p,int code,bool isShift) {
    p->isShiftDown = isShift;
    const bool isDown = code >= 0;
    if (isDown && (!p->isKeyDown || code != p->keyCode)) {
        if (p->irqWaiting & POK_KEY) p->isKeyLost = true;
        p->keyCode = code;
        p->irqWaiting |= POK_KEY & p->irqEnabled;
    }
    p->isKeyDown = isDown;
}

void POKBreak(POKEY *p) { p->irqWaiting |= POK_BREAK & p->irqEnabled; }

// *******************************************************************************************
//
//                                       The registers
//
// *******************************************************************************************

uint8_t KEEPINRAM(POKRead)(POKEY *p,int reg,int64_t now) {
    POKRun(p,now);
    const int64_t lines = (now - p->paddlesFrom) / ((p->reg[POK_SKCTL] & FAST_POTS) ? 1 : 114);
    switch (reg) {
        case 0 ... 7:   return (lines < p->paddle[reg]) ? lines : p->paddle[reg];
        case 8: {
            uint8_t busy = 0;
            for (int i = 0;i < 8;i++) if (lines < p->paddle[i]) busy |= 1 << i;
            return busy;
        }
        case 9:         return p->keyCode;
        case 10:        return (p->reg[POK_SKCTL] & SKCTL_RUNNING) ? POKNoise(now - p->noiseFrom,(p->reg[POK_AUDCTL] & 0x80) != 0) : 0xFF;
        case 13:        return p->serialIn;
        case 14:        return (uint8_t)~((p->irqWaiting & p->irqEnabled) | (p->sending < 0 ? POK_ALL_SENT : 0));
        case 15:        return 0xFF & ~((p->isFramingBad ? 0x80 : 0) | (p->isKeyLost ? 0x40 : 0) | (p->isOverrun ? 0x20 : 0) |
                                        (p->isLineLow ? 0x10 : 0) | (p->isShiftDown ? 0x08 : 0) | (p->isKeyDown ? 0x04 : 0));
    }
    return 0xFF;
}

void KEEPINRAM(POKWrite)(POKEY *p,int reg,uint8_t d,int64_t now) {
    POKRun(p,now);
    const uint8_t last = p->reg[reg];
    p->reg[reg] = d;
    switch (reg) {
        case POK_AUDCTL:
            if (d != last) for (int i = 0;i < POK_CHANNELS;i++) if (p->timerAt[i] > now + POKPeriod(p->reg,i)) p->timerAt[i] = now + POKPeriod(p->reg,i);
            break;
        case POK_STIMER:    for (int i = 0;i < POK_CHANNELS;i++) p->timerAt[i] = now + POKPeriod(p->reg,i);break;
        case POK_SKREST:    p->isFramingBad = p->isKeyLost = p->isOverrun = false;break;
        case POK_POTGO:     p->paddlesFrom = now;break;
        case POK_SEROUT:
            p->toSend = d;
            if (p->sending < 0) _StartSending(p,now);
            break;
        case POK_IRQEN:     p->irqEnabled = d;p->irqWaiting &= d;break;
        case POK_SKCTL:
            if (!(d & SKCTL_RUNNING)) { p->noiseFrom = now;p->toSend = p->sending = -1;p->sentAt = POK_NEVER; }
            else if (!(last & SKCTL_RUNNING)) p->noiseFrom = now;
            break;
    }
}
