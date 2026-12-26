// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atari_disk.c
//      Purpose :   Disk drives, and the serial port that they are on.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The Atari's drives are computers of their own, on a serial port. The Atari sends a command of five bytes, with its
//      command line low : the drive, what to do, a sector's number, and a sum. The drive says that it has it (A), does it, says
//      that it is complete (C), and sends or is sent the sector and its sum.
//
//      This does that, a byte at a time as POKEY sends them. It also has a quick way. Programs nearly all use the OS's own
//      routine, at $E459, so when the 6502 gets there the whole of it is done at once.
//
//      A disk is a file of sectors. An .atr has a header of 16 bytes first, and an .xfd hasn't. All of it is kept in memory, and
//      is saved when nothing has been written for a second.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "atari_machine.h"

#define ATR_HEADER      (16)
#define ATR_MAGIC       (0x0296)
#define BOOT_SECTORS    (3)                                                         // These are always 128 bytes.
#define SMALL           (128)
#define MOST            (512)
#define DISK_MOST       (16 * 1024 * 1024)
#define SAVE_FRAMES     (60)                                                        // It is written when there has been nothing for this long.

#define RECORDER        (0x60)                                                      // What the OS calls the cassette
#define FIRST_DRIVE     (0x31)                                                      // On the serial port
#define ACKNOWLEDGE     ('A')
#define REFUSE          ('N')
#define COMPLETE        ('C')
#define ERRED           ('E')

#define DCB             (0x0300)                                                    // Where the OS's routine is told what to do
#define STATUS_OK       (1)
#define STATUS_TIMEOUT  (138)
#define STATUS_REFUSED  (139)
#define STATUS_ERROR    (144)

typedef struct {
    char name[FS_MAXFILENAMESIZE+1];
    uint8_t *data;                                                                  // The sectors, without a header
    uint8_t header[ATR_HEADER];
    bool hasHeader,isChanged;
    int size,sectorSize,sectors;
} DISK;

static DISK disks[ATARI_DRIVES];
static bool isFast = true;
static int quiet = 0;                                                               // Frames since something was written

void DSKSetFast(bool on) { isFast = on;if (atariMemory.ram != NULL) MEMSetTrap(on || PRGIsProgram()); }
bool DSKGetFast(void) { return isFast; }
const char *DSKWhere(int drive) { return disks[drive].name; }

// *******************************************************************************************
//
//                                         The files
//
// *******************************************************************************************

static bool _Save(DISK *d) {
    if (!d->isChanged) return true;
    d->isChanged = false;
    const int32_t h = FSOpenMode(d->name,FSMODE_WRITE | FSMODE_CREATE);
    if (h < 0) { LOG("%s can't be written",d->name);return false; }
    bool ok = !d->hasHeader || FSWrite(h,d->header,ATR_HEADER) == ATR_HEADER;
    ok = ok && FSWrite(h,d->data,d->size) == d->size;
    return FSClose(h) >= 0 && ok;
}

static int _Offset(const DISK *d,int sector) {                                      // From 1
    if (d->sectorSize == SMALL || sector <= BOOT_SECTORS) return (sector - 1) * SMALL;
    return BOOT_SECTORS * SMALL + (sector - 1 - BOOT_SECTORS) * d->sectorSize;
}
static int _SizeOf(const DISK *d,int sector) { return (sector <= BOOT_SECTORS) ? SMALL : d->sectorSize; }

/**
 * @brief      Make an empty disk's file, as DOS 2 formats one, but without what starts it : what is free, and a directory.
 */
bool DSKCreate(const char *name) {
    enum { COUNT = 720,SIZE = 128,FREE = 707,FREE_AT = 360,DIRECTORY_END = 368,MAP_AT = 10,HEADER = 16 };
    static const uint8_t header[HEADER] = { 0x96,0x02,(COUNT * SIZE / 16) & 0xFF,(COUNT * SIZE / 16) >> 8,SIZE };
    static uint8_t sector[SIZE];
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    bool ok = h >= 0;
    if (ok) ok = FSWrite(h,(uint8_t *)header,HEADER) == HEADER;
    for (int s = 1;s <= COUNT && ok;s++) {
        memset(sector,0,sizeof(sector));
        if (s == FREE_AT) {
            sector[0] = 2;sector[1] = sector[3] = FREE & 0xFF;sector[2] = sector[4] = FREE >> 8;
            for (int i = 4;i < COUNT;i++) if (i < FREE_AT || i > DIRECTORY_END) sector[MAP_AT + (i >> 3)] |= 0x80 >> (i & 7);
        }
        ok = FSWrite(h,sector,SIZE) == SIZE;
    }
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    return ok;
}

bool DSKInsertData(int drive,const char *name,uint8_t *data,int size) {
    DISK *d = &disks[drive],new = { .sectorSize = SMALL };
    if (size < SMALL) { free(data);return false; }
    snprintf(new.name,sizeof(new.name),"%s",name);
    if ((data[0] | (data[1] << 8)) == ATR_MAGIC) {
        new.hasHeader = true;memcpy(new.header,data,ATR_HEADER);
        new.sectorSize = data[4] | (data[5] << 8);
        size -= ATR_HEADER;memmove(data,data + ATR_HEADER,size);
        if (new.sectorSize != 128 && new.sectorSize != 256 && new.sectorSize != 512) { free(data);return false; }
    } else if (size == 720 * 256 || size == 720 * 256 - BOOT_SECTORS * SMALL) new.sectorSize = 256;
    if (new.sectorSize > SMALL && size % new.sectorSize == 0) {                     // Some have the first three at full size, half empty.
        for (int i = 1;i < BOOT_SECTORS;i++) memmove(data + i * SMALL,data + i * new.sectorSize,SMALL);
        size -= BOOT_SECTORS * (new.sectorSize - SMALL);
        memmove(data + BOOT_SECTORS * SMALL,data + BOOT_SECTORS * new.sectorSize,size - BOOT_SECTORS * SMALL);
        if (new.hasHeader) { const int p = size / 16;new.header[2] = p;new.header[3] = p >> 8;new.header[6] = p >> 16; }
    }
    new.data = data;new.size = size;
    new.sectors = (new.sectorSize == SMALL || size <= BOOT_SECTORS * SMALL) ? size / SMALL : BOOT_SECTORS + (size - BOOT_SECTORS * SMALL) / new.sectorSize;
    _Save(d);free(d->data);
    *d = new;
    return true;
}

bool DSKInsert(int drive,const char *name) {
    if (name[0] == '\0') { _Save(&disks[drive]);free(disks[drive].data);memset(&disks[drive],0,sizeof(DISK));return true; }
    const int32_t h = STGIsAvailable() ? FSOpen((char *)name) : -1;
    if (h < 0) return false;
    const int32_t size = FSSize(h);
    uint8_t *data = (size > 0 && size <= DISK_MOST) ? malloc(size) : NULL;
    const bool ok = data != NULL && FSRead(h,data,size) == size;
    FSClose(h);
    if (!ok) { free(data);return false; }
    return DSKInsertData(drive,name,data,size);
}

void DSKUpdate(void) { if (++quiet == SAVE_FRAMES) for (int i = 0;i < ATARI_DRIVES;i++) _Save(&disks[i]); }

// *******************************************************************************************
//
//                                      What a drive does
//
// *******************************************************************************************

/**
 * @brief      How much a command sends, or wants.
 *
 * @param[out] isWrite  It wants it
 *
 * @return     Bytes, or -1 : there is no such command, or sector
 */
static int _Length(const DISK *d,uint8_t command,int sector,bool *isWrite) {
    const bool isSector = sector >= 1 && sector <= d->sectors;
    *isWrite = command == 'W' || command == 'P' || command == 'O';
    switch (command) {
        case 'R': case 'W': case 'P':   return isSector ? _SizeOf(d,sector) : -1;
        case 'S':                       return 4;
        case 'N': case 'O':             return 12;                                  // How it is laid out
        case '!': case '"':             return d->sectorSize;
    }
    return -1;
}

static void _Read(DISK *d,uint8_t command,int sector,uint8_t *to) {
    STGLoading();
    switch (command) {
        case 'R':   memcpy(to,d->data + _Offset(d,sector),_SizeOf(d,sector));break;
        case 'S':
            to[0] = 0x10 | (d->sectorSize == 256 ? 0x20 : 0) | (d->sectors == 1040 ? 0x80 : 0);
            to[1] = 0xFF;to[2] = 0xE0;to[3] = 0;
            break;
        case 'N': {
            const bool is1050 = d->sectorSize == SMALL && d->sectors == 1040;
            const int across = is1050 ? 26 : 18,sides = (d->sectors > 720 && !is1050) ? 2 : 1,tracks = d->sectors / across / sides;
            const uint8_t all[12] = { tracks,1,across >> 8,across,sides - 1,(d->sectorSize != SMALL || is1050) ? 4 : 0,d->sectorSize >> 8,d->sectorSize,0xFF,0,0,0 };
            memcpy(to,all,12);
            break;
        }
        default:                                                                    // Format it, and say that no sector is bad.
            memset(d->data,0,d->size);d->isChanged = true;quiet = 0;
            memset(to,0xFF,d->sectorSize);
            break;
    }
}

static void _Write(DISK *d,uint8_t command,int sector,const uint8_t *from) {
    if (command == 'O') return;                                                     // (It stays as it is.)
    memcpy(d->data + _Offset(d,sector),from,_SizeOf(d,sector));
    d->isChanged = true;quiet = 0;
}

// *******************************************************************************************
//
//                                       The quick way
//
// *******************************************************************************************

uint8_t DSKSum(const uint8_t *p,int count) {                                   // With its carries added in
    int sum = 0;
    while (count-- > 0) { sum += *p++;if (sum > 0xFF) sum -= 0xFF; }
    return sum;
}

static void _Return(uint8_t status) {                                               // From SIOV, with what it leaves
    MEMPoke(DCB + 3,status);
    cpu6502.y = status;
    cpu6502.p = (cpu6502.p & ~(M65_P_N | M65_P_Z | M65_P_C)) | (status & 0x80) | M65_P_C;
    const uint8_t s = cpu6502.s;
    cpu6502.pc = (atariMemory.ram[0x100 + ((s + 1) & 0xFF)] | (atariMemory.ram[0x100 + ((s + 2) & 0xFF)] << 8)) + 1;
    cpu6502.s = s + 2;
}

/**
 * @brief      The 6502 is at a JAM. If it is one of these, do what it is for, and let it go on.
 */
bool DSKTrapped(void) {
    const uint16_t at = cpu6502.pc;
    if (at == ATARI_TRAP && PRGIsProgram()) { cpu6502.jammed = false;PRGGoOn();return true; }
    if (at != ATARI_SIOV || !atariMemory.hasSIOTrap) return false;
    cpu6502.jammed = false;
    uint8_t block[12];
    for (int i = 0;i < 12;i++) block[i] = MEMPeek(DCB + i);
    const int drive = block[0] + block[1] - 1 - FIRST_DRIVE,sector = block[10] | (block[11] << 8);
    const uint16_t buffer = block[4] | (block[5] << 8);
    if (block[0] == RECORDER && isFast && (block[3] & 0x80)) {                      // (It reads one itself.)
        const int status = TPEWrite(buffer,block[8] | (block[9] << 8),(block[11] & 0x80) != 0);
        if (status >= 0) { _Return(status);return true; }
    }
    if (drive == 0 && PRGIsProgram() && block[2] != 'S') { PRGStart();return true; }
    if (drive == 0 && PRGIsProgram()) { _Return(STATUS_OK);return true; }
    if (!isFast || drive < 0 || drive >= ATARI_DRIVES || disks[drive].data == NULL) { // Not one here : the OS does it itself.
        cpu6502.pc = MEMPeek(ATARI_SIOV + 1) | (MEMPeek(ATARI_SIOV + 2) << 8);
        return true;
    }
    static uint8_t data[MOST];
    DISK *d = &disks[drive];
    bool isWrite;
    int length = _Length(d,block[2],sector,&isWrite);
    if (length < 0) { _Return((block[2] == 'R' || block[2] == 'W' || block[2] == 'P') ? STATUS_ERROR : STATUS_REFUSED);return true; }
    const int asked = block[8] | (block[9] << 8);
    if (isWrite) {
        for (int i = 0;i < length;i++) data[i] = (i < asked) ? MEMPeek(buffer + i) : 0;
        _Write(d,block[2],sector,data);
    } else {
        _Read(d,block[2],sector,data);
        for (int i = 0;i < length && i < asked;i++) MEMPoke(buffer + i,data[i]);
    }
    _Return(STATUS_OK);
    return true;
}

// *******************************************************************************************
//
//                                      The serial port
//
// *******************************************************************************************

#define US(n)           ((int64_t)(n) * 179 / 100)                                  // Cycles in so many microseconds
#define BYTE_CYCLES     (940)                                                       // At 19200 bits a second
#define FRAME           (5)                                                         // A command, with its sum

static enum { IDLE,COMMAND,WANTS_DATA,SENDING } state = IDLE;
static uint8_t in[MOST + 1],out[MOST + 8];
static int inCount = 0,inWanted = 0,outCount = 0,outAt = 0;
static uint8_t frame[FRAME];
static int64_t outTime = ATARI_NEVER;                                               // When the next byte has arrived
static int gapAt = -1;                                                              // Before this byte there is a wait,
static int64_t gap = 0;                                                             // of this long.
static bool isCommand = false;

static void _Send(int64_t at,int count,int gapBefore,int64_t gapTime) {
    outCount = count;outAt = 0;outTime = at + BYTE_CYCLES;gapAt = gapBefore;gap = gapTime;
}

void KEEPINRAM(DSKSetCommand)(bool isLow) {
    if (isLow && !isCommand) { state = COMMAND;inCount = 0;outCount = 0;outTime = ATARI_NEVER; }
    isCommand = isLow;
}

/**
 * @brief      All five bytes of a command have come.
 */
static void _Command(int64_t at) {
    state = IDLE;
    memcpy(frame,in,FRAME);
    const int drive = frame[0] - FIRST_DRIVE;
    if (drive < 0 || drive >= ATARI_DRIVES || disks[drive].data == NULL || DSKSum(frame,4) != frame[4]) return; // Not for one of these
    DISK *d = &disks[drive];
    bool isWrite;
    const int sector = frame[2] | (frame[3] << 8),length = _Length(d,frame[1],sector,&isWrite);
    out[0] = (length < 0) ? REFUSE : ACKNOWLEDGE;
    if (length < 0) { _Send(at + US(1000),1,-1,0);state = SENDING;return; }
    if (isWrite) { inWanted = length + 1;inCount = 0;_Send(at + US(1000),1,-1,0);state = WANTS_DATA;return; }
    out[1] = COMPLETE;
    _Read(d,frame[1],sector,out + 2);out[2 + length] = DSKSum(out + 2,length);
    _Send(at + US(1000),length + 3,1,US(3000));
    state = SENDING;
}

/**
 * @brief      A byte has gone out of POKEY.
 */
void DSKSent(uint8_t d,int64_t at,int bitCycles) {
    if (state == COMMAND) {
        in[inCount++] = d;
        if (inCount == FRAME) _Command(at);
    } else if (state == WANTS_DATA) {
        in[inCount++] = d;
        if (inCount < inWanted) return;
        const bool ok = DSKSum(in,inWanted - 1) == in[inWanted - 1];
        if (ok) _Write(&disks[frame[0] - FIRST_DRIVE],frame[1],frame[2] | (frame[3] << 8),in);
        out[0] = ok ? ACKNOWLEDGE : REFUSE;out[1] = COMPLETE;
        _Send(at + US(1000),ok ? 2 : 1,1,US(3000));
        state = SENDING;
    }
}

int64_t KEEPINRAM(DSKNext)(void) { return outTime; }

void KEEPINRAM(DSKRun)(int64_t now) {
    while (outTime <= now) {
        POKReceive(&atari.pokey,out[outAt++]);
        if (outAt >= outCount) { outTime = ATARI_NEVER;if (state == SENDING) state = IDLE; }
        else outTime += BYTE_CYCLES + ((outAt == gapAt) ? gap : 0);
    }
}

void DSKReset(void) {
    for (int i = 0;i < ATARI_DRIVES;i++) _Save(&disks[i]);
    state = IDLE;outTime = ATARI_NEVER;isCommand = false;
}
