// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atari_video.c
//      Purpose :   The Atari's picture, on the display.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Core 0 queues each line that the GTIA has drawn, as a byte for each pixel of high resolution. Core 1 makes them the
//      display's. The PC does it at once. A line the same as it was in the last frame isn't drawn.
//
//      It is 352 x 240, shown 3 x 3, so 1056 x 720 of the display's 1280 x 720.
//

#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "common_module.h"
#include "display_module.h"
#include "atari_machine.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#endif

#define SHOWN           (352)                                                       // Pixels of high resolution
#define SKIP            ((GTI_PIXELS - SHOWN) / 2)
#define SCALE           (3)
#define WIDTH           (SHOWN * SCALE)
#define LEFT            ((DSP_WIDTH - WIDTH) / 2 * DSP_BYTES_PER_PIXEL)
#define TOP             ((DSP_HEIGHT - ATARI_LINES * SCALE) / 2)
#define COLOURS         (256)

static volatile bool redraw = true;                                                 // The next frame, all of it
static ATARILINE *seen;                                                             // The last frame's
static uint32_t colours[COLOURS];

static void *_Allocate(int size,bool internal) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | (internal ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM));
    #endif
}

static int _Level(float f) { return (f < 0.0f) ? 0 : (f > 1.0f) ? 255 : (int)(f * 255.0f + 0.5f); }

/**
 * @brief      A colour is a hue (0 is grey), and a brightness. The hues are steps round the colour wheel, back from the burst's
 *             yellow through red and blue to green.
 */
void VIDSetPAL(bool on) {
    const float step = on ? 22.5f : 25.7f,first = on ? 168.0f : 180.0f,strength = 0.21f;
    for (int c = 0;c < COLOURS;c++) {
        const float y = (c & 15) / 15.0f * 0.95f + ((c & 15) ? 0.03f : 0.0f);
        const int hue = c >> 4;
        const float angle = (first - (hue - 1) * step) * 3.14159265f / 180.0f;
        const float u = hue ? strength * cosf(angle) : 0.0f,v = hue ? strength * sinf(angle) : 0.0f;
        const float r = y + 1.14f * v,g = y - 0.395f * u - 0.581f * v,b = y + 2.032f * u;
        colours[c] = (_Level(r) << 16) | (_Level(g) << 8) | _Level(b);
    }
}

/**
 * @brief      Draw a line, if it isn't what is there already. A pixel is 3 across, so 4 of them are 9 words.
 */
static void KEEPINRAM(_Do)(const ATARILINE *l) {
    static bool all = false;
    if (l->line == 0) { all = redraw;redraw = false; }
    ATARILINE *was = &seen[l->line];
    if (!all && memcmp(was,l,sizeof(*l)) == 0) return;
    *was = *l;
    uint8_t *buffer = DSPRowBuffer();
    uint32_t *to = (uint32_t *)(buffer + LEFT);
    const uint8_t *p = l->pixels + SKIP;
    for (int x = 0;x < SHOWN;x += 4,p += 4,to += 9) {
        const uint32_t a = colours[p[0]],b = colours[p[1]],c = colours[p[2]],d = colours[p[3]];
        to[0] = a | (a << 24);to[1] = (a >> 8) | (a << 16);to[2] = (a >> 16) | (b << 8);
        to[3] = b | (b << 24);to[4] = (b >> 8) | (c << 16);to[5] = (c >> 16) | (c << 8);
        to[6] = c | (d << 24);to[7] = (d >> 8) | (d << 16);to[8] = (d >> 16) | (d << 8);
    }
    DSPRowOutput(buffer,LEFT,WIDTH * DSP_BYTES_PER_PIXEL,TOP + l->line * SCALE,SCALE);
}

// *******************************************************************************************
//
//                                          The queue
//
// *******************************************************************************************

#ifdef RUNTIME

static bool _QueueInitialise(void) { return true; }
void VIDLine(const ATARILINE *l) { _Do(l); }
bool VIDReady(void) { return true; }
void VIDFlush(void) { }

#else

#define JOBS            (256)                                                       // More than a frame, and a power of 2
#define WAKE_AT         (8)                                                         // Waking the task costs more than queueing.
#define VIDEO_CORE      (1)
#define VIDEO_PRIORITY  (3)                                                         // Below the sound's and USB's

static ATARILINE *jobs;
static uint32_t added = 0,taken = 0;                                                // Ever
static bool sleeping = false;
static TaskHandle_t task = NULL;

#define GET(v)      __atomic_load_n(&(v),__ATOMIC_SEQ_CST)
#define SET(v,n)    __atomic_store_n(&(v),n,__ATOMIC_SEQ_CST)

static void KEEPINRAM(_Task)(void *arg) {
    while (true) {
        while (taken != GET(added)) { _Do(&jobs[taken % JOBS]);SET(taken,taken + 1); }
        SET(sleeping,true);                                                         // None : sleep, unless one came just now
        if (taken == GET(added)) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        SET(sleeping,false);
    }
}

static void KEEPINRAM(_Wake)(void) { if (GET(sleeping)) xTaskNotifyGive(task); }

void KEEPINRAM(VIDLine)(const ATARILINE *l) {
    if (added - GET(taken) >= JOBS) { _Wake();while (added - GET(taken) >= JOBS) { } }
    jobs[added % JOBS] = *l;
    SET(added,added + 1);
    if (l->line == ATARI_LINES - 1 || added - GET(taken) >= WAKE_AT) _Wake();
}

bool KEEPINRAM(VIDReady)(void) { return GET(taken) == GET(added); }

/**
 * @brief      Wait until everything queued is drawn, as the frame buffer is wanted.
 */
void VIDFlush(void) {
    if (xTaskGetCurrentTaskHandle() == task) return;                                // (It is the drawing that wants it.)
    _Wake();
    while (!VIDReady()) vTaskDelay(1);
}

static bool _QueueInitialise(void) {
    jobs = _Allocate(JOBS * sizeof(ATARILINE),false);
    if (jobs == NULL) return false;
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(VIDFlush);
    return true;
}

#endif

bool VIDInitialise(void) {
    seen = _Allocate(ATARI_LINES * sizeof(ATARILINE),false);
    return seen != NULL && _QueueInitialise();
}


void VIDRedraw(void) { redraw = true; }
