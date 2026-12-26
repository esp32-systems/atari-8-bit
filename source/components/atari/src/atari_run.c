// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atari_run.c
//      Purpose :   Running the Atari in real time, or faster.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdlib.h>
#include "storage_module.h"
#include "common_module.h"
#include "sound_module.h"
#include "display_module.h"
#include "atari_machine.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define SEEN_US         (16000)                                                     // Faster than real : drawn this often,
#define TURBO_PERCENT   (95)                                                        // Of a frame, for turbo. The rest is USB and so on
#define LATE_US         (40000)                                                     // and when late, this often

static int speed = 1;
static bool paused = false,drawNext = false;
static uint32_t framesLeft = 0;                                                     // Paused, but run these first
static uint64_t startTime = 0;                                                      // The next is due at the start,
static int64_t startClock = 0;                                                      // and as long after as the Atari's clock is after this
static ATARISTATISTICS statistics;

/**
 * @brief      Keep in step with the display, if its frames are as long as the Atari's (or nearly) : each is begun a
 *             little before the display gets to it. Drawing is quicker than that is shown, and later than the one
 *             before, so a picture is never seen half drawn.
 */
#define BEFORE_US       (1800)                                                      // Before the display's sync
#define NEARLY_US       (100)                                                       // How different they can be
#define NUDGE_US        (100)                                                       // The most a frame is moved

static void _KeepInStep(uint64_t due,uint32_t frameTime) {
    uint64_t sync;
    uint32_t period;
    statistics.outOfStep = -1;
    if (speed != 1 || !DSPGetSync(&sync,&period) || abs((int)period - (int)frameTime) > NEARLY_US) return;
    int late = (int)((int64_t)(due - sync) % (int)period) + BEFORE_US;              // How long after the ideal time
    late %= (int)period;
    if (late > (int)period / 2) late -= period;
    if (late < -(int)period / 2) late += period;
    statistics.outOfStep = abs(late);
    int move = -late / 8;
    if (move > NUDGE_US) move = NUDGE_US;
    if (move < -NUDGE_US) move = -NUDGE_US;
    if (move == 0) move = -late;
    startTime += move;
}

static void _StartAgain(void) { startTime = COMClockMicroseconds();startClock = ATAClock(); }

void ATASetSpeed(int times) {
    speed = (times < 0) ? 0 : (times > ATARI_MAX_SPEED) ? ATARI_MAX_SPEED : times;
    _StartAgain();
}
int ATAGetSpeed(void) { return speed; }

void ATAPause(bool on) { paused = on;framesLeft = 0;_StartAgain(); }
bool ATAIsPaused(void) { return paused; }
void ATARunFrames(uint32_t frames) { ATAPause(true);framesLeft = frames; }
uint32_t ATAFramesLeft(void) { return framesLeft; }
void ATADrawNextFrame(void) { drawNext = true;VIDRedraw(); }
ATARISTATISTICS *KEEPINRAM(ATAGetStatistics)(void) { return &statistics; }

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 */
bool ATAUpdate(void) {
    static uint64_t lastDrawn = 0;
    if (paused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    const uint32_t frameTime = (uint32_t)((int64_t)atari.antic.lines * ANT_CYCLES * 1000000 / ATAClockRate());
    bool draw = true;
    static bool wasTurning = false;                                                 // Flat out while a tape is
    const bool isTurning = TPEIsTurning();
    if (wasTurning && !isTurning) _StartAgain();
    wasTurning = isTurning;
    const int times = isTurning ? 0 : speed;
    if (times != 0) {
        uint64_t due = startTime + (ATAClock() - startClock) * 1000000 / ATAClockRate() / times;
        if (now < due) return false;
        if (now - due > frameTime * 10) { _StartAgain();due = now; }                // Far too late : start again from here.
        _KeepInStep(due,frameTime);
        draw = now - due < frameTime || now - lastDrawn >= LATE_US;
    }
    if (times != 1) draw = now - lastDrawn >= SEEN_US;
    if (!VIDReady()) draw = false;                                                  // The machine never waits for the picture.
    if (drawNext) { drawNext = false;draw = true; }
    #ifdef CPU_DEBUGGER
    static bool wasShowing = false;                                                 // Don't draw over its screen.
    const bool isShowing = DBGIsShowing();
    if (isShowing) draw = false; else if (wasShowing) VIDRedraw();
    wasShowing = isShowing;
    #endif
    if (draw) { lastDrawn = now;statistics.drawn++; }
    ATARunFrame(draw);
    if (TPEIsTurning() || (!DSKGetFast() && TPEIsMoving())) STGLoading();           // Flash the LED
    VIDFrame();
    statistics.frames++;
    const int taken = COMClockMicroseconds() - now;
    statistics.busy += taken;
    if (times != 0) ATAAdjustTurbo(taken,frameTime / times * TURBO_PERCENT / 100);
    if (framesLeft != 0) framesLeft--;
    return true;
}
