// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atari_tape.c
//      Purpose :   The cassette recorder : its motor, what is heard and recorded, and doing it quickly.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The signal goes into POKEY, a byte at a time, and as it is for a program that measures its speed (SKSTAT). Such programs, and
//      all of them with the disks at their real speed, take as long as they did.
//
//      The quick way catches the OS's own routine, which the drive has too (see atari_disk.c). There, a block that nothing is listening
//      for waits, so none is missed.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "tape_module.h"
#include "atari_machine.h"

#define TAPE_MOST       (8 * 1024 * 1024)
#define SAVE_FRAMES     (60)                                                        // It is written when there has been nothing for this long.
#define LISTEN_READS    (8)                                                         // Something that reads the signal does it at least so many times in a frame. (The OS's keyboard does it once.)
#define LEAD_MS         (10)                                                        // A block that is held starts this long after it is wanted.

#define FIRST_GAP       (20000)                                                     // Milliseconds, before the first block that is recorded,
#define NEXT_GAP        (260)                                                       // and before others.

#define BOOT_HOLD       (120)                                                       // Frames that START is held
#define BOOT_EVERY      (60)                                                        // Then RETURN this often, until the motor goes on,
#define BOOT_MOST       (3000)                                                      // or this
#define WANTED_SECONDS  (25)                                                        // It is still being loaded this long after (the ROM waits 20)
#define RUN_AFTER       (60)                                                        // The motor has been off this long : it has loaded.

static char where[FS_MAXFILENAMESIZE+1] = "";
static uint8_t *data = NULL;
static int size = 0;
static TAPE tape;
static bool isMotorOn = false,isChanged = false;
static int quiet = 0;                                                               // Frames since something was recorded
static int reads = 0;                                                               // Of the signal, in this frame
static bool isListening = false;                                                    // Something was, in the last
static int64_t motorSince = 0,sentUntil = 0,wantedAt = 0;                           // When it was last listened to
static int blockAt = -1,blockBaud = 0,recordedBaud = 0;                             // What is being recorded : where its block is in the file
static enum { NO_START,BOOT,WAITS_FOR_CLOAD,CLOADS } starting = NO_START;
static int startFrames = 0;

const char *TPEWhere(void) { return where; }
int TPEPercent(void) { return TAPPercent(&tape); }

// *******************************************************************************************
//
//                                          The file
//
// *******************************************************************************************

static void _Save(void) {
    if (!isChanged) return;
    isChanged = false;
    const int32_t h = FSOpenMode(where,FSMODE_WRITE | FSMODE_CREATE);
    if (h < 0) { LOG("%s can't be written",where);return; }
    if (FSWrite(h,data,size) != size) LOG("%s can't be written",where);
    FSClose(h);
}

static void _TakeOut(void) {
    _Save();
    free(data);data = NULL;size = 0;where[0] = '\0';blockAt = -1;starting = NO_START;
    memset(&tape,0,sizeof(tape));
}

bool TPEInsertData(const char *name,uint8_t *new,int newSize) {
    TAPE t;
    if (!TAPInsert(&t,new,newSize,ATAClockRate())) { LOG("%s isn't a tape",name);free(new);return false; }
    _TakeOut();
    data = new;size = newSize;tape = t;recordedBaud = 0;
    snprintf(where,sizeof(where),"%s",name);
    TAPSetMotor(&tape,isMotorOn,ATAClock());
    return true;
}

bool TPENew(const char *name) {
    static const uint8_t empty[8] = "FUJI";
    const int32_t h = STGIsAvailable() ? FSOpen((char *)name) : -1;
    if (h >= 0) { FSClose(h);LOG("%s is something else",name);return false; }      // Don't write over it.
    uint8_t *new = malloc(sizeof(empty));
    if (new == NULL) return false;
    memcpy(new,empty,sizeof(empty));
    return TPEInsertData(name,new,sizeof(empty));
}

bool TPEInsert(const char *name) {
    if (name[0] == '\0') { _TakeOut();return true; }
    const int32_t h = STGIsAvailable() ? FSOpen((char *)name) : -1;
    if (h < 0) return false;
    const int32_t newSize = FSSize(h);
    uint8_t *new = (newSize > 0 && newSize <= TAPE_MOST) ? malloc(newSize) : NULL;
    const bool ok = new != NULL && FSRead(h,new,newSize) == newSize;
    FSClose(h);
    if (!ok) { free(new);return false; }
    return TPEInsertData(name,new,newSize);
}

void TPERewind(void) {
    TAPRewind(&tape);
    TAPSetMotor(&tape,isMotorOn,ATAClock());
}

// *******************************************************************************************
//
//                                          Playing
//
// *******************************************************************************************

void KEEPINRAM(TPESetMotor)(bool on) {
    if (on == isMotorOn) return;
    const int64_t now = ATAClock();
    isMotorOn = on;motorSince = sentUntil = wantedAt = now;blockAt = -1;
    if (data != NULL) TAPSetMotor(&tape,on,now);
}

/**
 * @brief      In the quick way, a block that nobody is waiting for doesn't go past.
 */
static bool _IsHeld(int64_t now) {
    return DSKGetFast() && !(atari.pokey.irqEnabled & POK_RECEIVED) && !isListening && reads < LISTEN_READS && TAPIsBetween(&tape,now);
}

void KEEPINRAM(TPERun)(int64_t now) {
    if (!isMotorOn || data == NULL) return;
    if (_IsHeld(now)) TAPHold(&tape,now + LEAD_MS * tape.clock / 1000); else wantedAt = now;
    int d;
    while ((d = TAPRun(&tape,now)) >= 0) POKReceive(&atari.pokey,d);
}

int64_t KEEPINRAM(TPENext)(void) { return (isMotorOn && data != NULL) ? TAPNext(&tape) : ATARI_NEVER; }

void TPELoseByte(int64_t now) { TAPLoseByte(&tape,now); }

bool TPEIsLow(int64_t now) {
    reads++;
    return isMotorOn && data != NULL && TAPIsLow(&tape,now);
}

/**
 * @brief      The OS wants a block, and is given it at once.
 *
 * @return     What the OS's routine would say, or -1 : there is no tape
 */
int TPERead(uint16_t to,int count) {
    if (data == NULL) return -1;
    int length;
    const uint8_t *block = TAPBlock(&tape,&length,ATAClock());
    if (block == NULL) return TPE_TIMEOUT;
    for (int i = 0;i < count && i < length;i++) MEMPoke(to + i,block[i]);
    if (length <= count) return TPE_TIMEOUT;
    return (DSKSum(block,count) == block[count]) ? TPE_OK : TPE_BAD_SUM;
}

// *******************************************************************************************
//
//                                         Recording
//
// *******************************************************************************************

static bool _Append(const void *what,int count) {
    uint8_t *bigger = (size + count <= TAPE_MOST) ? realloc(data,size + count) : NULL;
    if (bigger == NULL) return false;
    memcpy(bigger + size,what,count);
    data = bigger;size += count;
    tape.file = data;                                                               // (It may have moved.)
    if (TAPIsAtEnd(&tape)) tape.at = size;                                          // It is after what was recorded.
    tape.size = size;
    isChanged = true;quiet = 0;
    return true;
}

static void _StartPart(const char *name,int number) {
    const uint8_t part[8] = { name[0],name[1],name[2],name[3],0,0,number & 0xFF,number >> 8 };
    _Append(part,sizeof(part));
}

static void _StartBlock(int gap,int baud) {
    if (baud != recordedBaud) { _StartPart("baud",baud);recordedBaud = baud; }
    _StartPart("data",(gap > 0xFFFF) ? 0xFFFF : gap);
    blockAt = size;blockBaud = baud;
}

static void _Record(const uint8_t *from,int count) {
    if (!_Append(from,count)) return;
    const int length = size - blockAt;
    data[blockAt - 4] = length & 0xFF;data[blockAt - 3] = length >> 8;
}

/**
 * @brief      A byte has gone out of POKEY, with the motor on. What is recorded goes after all that is on the tape already.
 */
void TPESent(uint8_t d,int64_t at,int bitCycles) {
    if (data == NULL || bitCycles <= 0) return;
    const int baud = (ATAClockRate() + bitCycles / 2) / bitCycles;
    const int64_t from = at - (int64_t)bitCycles * 10;
    const int gap = (from - sentUntil) * 1000 / ATAClockRate();
    if (blockAt < 0 || gap > 5 || baud != blockBaud || size - blockAt > 0xFFF0) _StartBlock((gap < 0) ? 0 : gap,baud);
    _Record(&d,1);
    sentUntil = at;
}

int TPEWrite(uint16_t from,int count) {
    if (data == NULL) return -1;
    const bool isFirst = blockAt < 0;
    _StartBlock(isFirst ? FIRST_GAP : NEXT_GAP,600);
    uint8_t *block = malloc(count + 1);
    if (block == NULL) return TPE_TIMEOUT;
    for (int i = 0;i < count;i++) block[i] = MEMPeek(from + i);
    block[count] = DSKSum(block,count);
    _Record(block,count + 1);
    free(block);
    return TPE_OK;
}

bool TPEIsMoving(void) { return isMotorOn; }

/**
 * @return     true if it can all go flat out. Some games leave the motor on, and play : they don't listen to it.
 */
bool TPEIsTurning(void) {
    return DSKGetFast() && isMotorOn && data != NULL && !TAPIsAtEnd(&tape) && ATAClock() - wantedAt < (int64_t)WANTED_SECONDS * tape.clock;
}

// *******************************************************************************************
//
//                                        Starting one
//
// *******************************************************************************************

/**
 * @return     true if it is a BASIC program, for CLOAD. A tape that starts by itself says how many blocks it has instead.
 */
bool TPEIsBASIC(void) {
    TAPE t = tape;
    int length;
    TAPRewind(&t);
    const uint8_t *block = TAPBlock(&t,&length,0);
    return block != NULL && length > 5 && block[3] == 0 && block[4] == 0;
}

/**
 * @brief      Start it, after a reset. One that starts by itself has START held for it, then RETURN, as people did. For BASIC,
 *             somebody else types CLOAD, and this types RUN afterwards.
 */
void TPEStart(void) { starting = TPEIsBASIC() ? WAITS_FOR_CLOAD : BOOT;startFrames = 0; }

void TPEUpdate(void) {
    isListening = reads >= LISTEN_READS;reads = 0;
    if (++quiet == SAVE_FRAMES) _Save();
    switch (starting) {
        case BOOT:
            startFrames++;
            if (startFrames < BOOT_HOLD) atari.gtia.consoleKeys &= ~CONSOLE_START;
            else if (startFrames % BOOT_EVERY == 0) KEYType("\n");
            if (isMotorOn || startFrames > BOOT_MOST) starting = NO_START;
            break;
        case WAITS_FOR_CLOAD:
            if (isMotorOn) { starting = CLOADS;startFrames = 0; }
            break;
        case CLOADS:
            startFrames = isMotorOn ? 0 : startFrames + 1;
            if (startFrames > RUN_AFTER) { starting = NO_START;KEYType("RUN\n"); }
            break;
        default:
            break;
    }
}

void TPEReset(void) {
    isMotorOn = false;isListening = false;starting = NO_START;blockAt = -1;
    TAPSetMotor(&tape,false,ATAClock());
    tape.clock = ATAClockRate();
}
