// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Atari 8-bit emulator, on the board and on the PC.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      In the runtime, these options can be given (help.txt has them too) :
//
//          -model <name>       130xe, 65xe, 800xl, 600xl, 1200xl, 800, 400 or xegs
//          -pal -ntsc          Which television
//          -basic -nobasic     With BASIC, or not
//          -load <file>        A program, cartridge, disk or tape (from the PC, not the storage), and start it
//          -program <path>     A program or cartridge on the storage
//          -tape <path>        A tape on the storage. If it isn't there, it is an empty one
//          -a -b -c -d <path>  A disk on the storage, in drive 1 to 4
//          -artifacts          The colours an NTSC television makes of high resolution : -artifacts2 is the other way round
//          -realdisk           Disks at their real speed
//          -turbo              The 6502 as fast as it will go
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames, then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save all the RAM when it closes : 64K, then the 130XE's other 64K
//          -debug              Start stopped, in the debugger (Scroll Lock)
//          -type <text>        Type this once it is ready. \n is RETURN
//

#include "atari8.h"
#include "atari_machine.h"
#include "control_module.h"
#include "input.h"
#include "menu.h"
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define FLAT_OUT_US     (14000)
#define REPORT_FRAMES   (500)
#define MOST_LOADED     (4 * 1024 * 1024)

static ROMFILE roms[ATARI_ROMS + 1] = {                                             // In ATARIROM's order. Which are needed depends on the model
    { "co61598b.rom",0x4000,true },{ "co24947a.rom",0x2000,true },{ "co60302a.rom",0x2000,true },{ "basica.rom",0x2000,true },
    { "co12399b.rom",0x0800,true },{ "co12499b.rom",0x1000,true },{ "co14599b.rom",0x1000,true },
    { "co12499a.rom",0x1000,true },{ "co14599a.rom",0x1000,true },{ "co15199.rom",0x1000,true },{ "co15299.rom",0x1000,true },
    { "co60616b.rom",0x2000,true },{ "co60617b.rom",0x2000,true },{ "co62024.rom",0x4000,true },{ "c101687.rom",0x8000,true },{ NULL }
};

static bool isModelAsked = false;                                                   // With -model
static bool startsTape = false;                                                     // -load had one.
static int speed = -1;
static uint32_t framesWanted = 0;
static const char *pictureFile = NULL,*dumpFile = NULL,*typeText = NULL,*loadFile = NULL;

static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-pal") == 0) ATASetPAL(true);
        if (strcmp(option,"-ntsc") == 0) ATASetPAL(false);
        if (strcmp(option,"-basic") == 0) ATASetBASIC(true);
        if (strcmp(option,"-nobasic") == 0) ATASetBASIC(false);
        if (strcmp(option,"-artifacts") == 0) ATASetArtifacts(1);
        if (strcmp(option,"-artifacts2") == 0) ATASetArtifacts(2);
        if (strcmp(option,"-realdisk") == 0) DSKSetFast(false);
        if (strcmp(option,"-turbo") == 0) ATASetTurbo(true);
        #ifdef CPU_DEBUGGER
        if (strcmp(option,"-debug") == 0) DBGStartStopped();
        #endif
        if (value == NULL) continue;
        if (option[0] == '-' && option[1] >= 'a' && option[1] < 'a' + ATARI_DRIVES && option[2] == '\0') {
            if (!DSKInsert(option[1] - 'a',value)) LOG("%s can't be used as a disk",value);
        }
        if (strcmp(option,"-tape") == 0 && !TPEInsert(value) && !TPENew(value)) LOG("%s can't be used",value);
        if (strcmp(option,"-program") == 0 && !PRGInsert(value)) LOG("%s can't be used",value);
        if (strcmp(option,"-model") == 0) {
            int model = 0;
            while (model < MODELS && strcasecmp(value,ATAGetModelInfo(model)->name) != 0) model++;
            if (model < MODELS) { ATASetModel(model);isModelAsked = true; } else LOG("There is no %s",value);
        }
        if (strcmp(option,"-speed") == 0) speed = atoi(value);
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-type") == 0) typeText = value;
        if (strcmp(option,"-load") == 0) loadFile = value;
    }
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { LOG("Can't write %s",pictureFile);return false; }
    VIDRedraw();ATARunFrame(true);
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    fwrite(atariMemory.ram,1,ATARI_RAM,f);
    return fclose(f) == 0;
}

/**
 * @brief      -load : a program, a cartridge or a disk, from the PC. What a disk has written to it goes in the storage's
 *             top directory.
 */
static bool _Load(void) {
    FILE *f = fopen(loadFile,"rb");
    uint8_t *data = (f == NULL) ? NULL : malloc(MOST_LOADED);
    const int size = (data == NULL) ? 0 : (int)fread(data,1,MOST_LOADED,f);
    if (f != NULL) fclose(f);
    if (size == 0) { free(data);LOG("%s can't be loaded",loadFile);return false; }
    const char *name = strrchr(loadFile,'/'),*type = strrchr(loadFile,'.');
    char where[FS_MAXFILENAMESIZE+1];
    snprintf(where,sizeof(where),"/%s",(name == NULL) ? loadFile : name + 1);
    const bool isDisk = type != NULL && (strcasecmp(type,".atr") == 0 || strcasecmp(type,".xfd") == 0);
    if (type != NULL && strcasecmp(type,".cas") == 0) { startsTape = TPEInsertData(where,data,size);return startsTape; }
    return isDisk ? DSKInsertData(0,where,data,size) : PRGInsertData(where,data,size);
}

#ifdef CPU_DEBUGGER
static uint8_t _ReadPage(int page,uint16_t a) { return atariMemory.ram[page * 0x10000 + a]; }

/**
 * @brief      The machine's own part of the debugger's screen. 
 */
static void _Information(int item,const char **name,char *value) {
    static const char *names[] = { "LIN","CYC","DL","IR","DMA","NMI","IEN","IST","PB" };
    *name = names[item];
    switch (item) {
        case 0:     sprintf(value,"%d",ATALine());break;
        case 1:     sprintf(value,"%d",ATALine() * ANT_CYCLES + (int)(ATAClock() % ANT_CYCLES));break;
        case 2:     sprintf(value,"%04X",atari.antic.list);break;
        case 3:     sprintf(value,"%02X",atari.antic.instruction);break;
        case 4:     sprintf(value,"%02X",atari.antic.dmactl);break;
        case 5:     sprintf(value,"%02X",atari.antic.nmien);break;
        case 6:     sprintf(value,"%02X",atari.pokey.irqEnabled);break;
        case 7:     sprintf(value,"%02X",atari.pokey.irqWaiting);break;
        case 8:     sprintf(value,"%02X",atariMemory.portB);break;
    }
}
#endif

/**
 * @brief      Only the ROMs of the model that is chosen have to be there. If they aren't, use a model that has its own, unless this
 *             one was asked for. If there is none, wait for them.
 *
 * @return     false : they aren't coming.
 */
static bool _CheckROMs(void) {
    const char *missing = ATAMissingROMs(ATAGetModel());
    if (missing[0] == '\0') return true;
    for (int i = 0;i < MODELS && !isModelAsked;i++) {
        if (ATAMissingROMs(i)[0] != '\0') continue;
        LOG("There are no ROMs for the %s, so it is the %s",ATAGetModelInfo(ATAGetModel())->name,ATAGetModelInfo(i)->name);
        ATASetModel(i);
        return true;
    }
    missing = ATAMissingROMs(ATAGetModel());
    for (int i = 0;i < ATARI_ROMS;i++) if (strstr(missing,roms[i].name) != NULL) roms[i].isOptional = false;
    CTLSetWaiting(true);
    if (!ROMLoad("atari-8-bit",roms,CTLUpdate)) return false;
    ATASetROMs(roms);
    CTLSetWaiting(false);
    return true;
}

int MAINPROGRAM(void) {
    STGInitialise();SETReadDisplay();                                               // (It says what the display is.)
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    NETInitialise();
    if (!ATAInitialise()) { LOG("Not enough memory");return 1; }
    if (!ROMLoad("atari-8-bit",roms,CTLUpdate)) return 1;
    ATASetROMs(roms);
    if (AUDInitialise(SNDGetSampleFrequency())) SNDSetSource(AUDFill);
    INPInitialise();
    SETSetVolume(SETGetVolume());
    SETLoad();
    #ifdef CPU_DEBUGGER
    DBGSetMachine(MEMPeek,_Information,INPRestart);
    DBGSetPages(_ReadPage,2,0);
    DBGSetIdle(CTLUpdate);                                                          // Commands work in it too.
    #endif
    _Options();
    if (!_CheckROMs()) return 1;
    if (loadFile != NULL) { if (!_Load()) return 1; }
    if (startsTape) INPStartTape(); else INPRestart();
    if (typeText != NULL) INPTypeWhenReady(typeText);
    if (speed >= 0) ATASetSpeed(speed);
    #ifndef RUNTIME
    LOG("Internal memory : %d free, %d of it for DMA",(int)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
        (int)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
    #endif
    LOG("Atari started");
    ATARISTATISTICS *s = ATAGetStatistics(),last = *s;
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        bool enough = false;
        CTLUpdate();
        if (MENUpdate()) { COMUpdate();continue; }
        INPUpdate();
        while (ATAUpdate()) {
            INPFrame();
            enough = framesWanted != 0 && s->frames >= framesWanted;
            if (s->frames % REPORT_FRAMES == 0 && framesWanted == 0) {
                LOG("%d%% busy, %d of %d drawn, %dus out of step",(int)((s->busy - last.busy) / (REPORT_FRAMES * 200)),
                    (int)(s->drawn - last.drawn),REPORT_FRAMES,s->outOfStep);
                last = *s;
            }
            if (enough || ATAGetSpeed() != 0 || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        if (enough) break;
        COMUpdate();
    }
    DSKReset();                                                                     // (It saves what was written.)
    if (pictureFile != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
