#ifndef RVL_OS_H
#define RVL_OS_H

// Revolution SDK OS functions the game calls. MEM2 arena, debug output, cache flushing, panic and fatal-error
// screens, system (IPL) font.
extern "C" {
void *OSGetMEM2ArenaLo(void);
void *OSGetMEM2ArenaHi(void);
void OSSetMEM2ArenaLo(void *pvNewLo);
void OSReport(const char *pcMessage, ...);
void DCFlushRange(void *pvStart, unsigned long ulBytes);
void DCStoreRangeNoSync(void *pvStart, unsigned long ulBytes);
void PPCSync(void);
void OSPanic(const char *pcFile, int iLine, const char *pcMessage, ...);
// Fatal-error screen with its text and background colours.
struct _GXColor;
void OSFatal(_GXColor xForeground, _GXColor xBackground, const char *pcMessage);
// Processor exceptions an error handler can be installed for, and the handler type.
struct OSContext;
typedef unsigned short OSError;
enum {
    OS_ERROR_DSI = 2,
    OS_ERROR_ISI = 3,
    OS_ERROR_ALIGNMENT = 5,
    OS_ERROR_PROTECTION = 15,
    OS_ERROR_FPE = 16
};
typedef void (*OSErrorHandler)(OSError error, OSContext *pxContext, unsigned long ulDSISR, unsigned long ulDAR);
OSErrorHandler OSSetErrorHandler(OSError error, OSErrorHandler pfnHandler);
// Reset and power button callbacks (each returns the previous one).
typedef void (*OSResetCallback)(void);
typedef void (*OSPowerCallback)(void);
OSResetCallback OSSetResetCallback(OSResetCallback pfnCallback);
OSPowerCallback OSSetPowerCallback(OSPowerCallback pfnCallback);
// Time base = bus clock ticks / 4.
unsigned long OSGetTick(void);
// Leaving the game: back to the Wii Menu, or reset.
void OSReturnToMenu(void);
void OSRestart(unsigned long ulResetCode);
// Threads (OSThread is declared in Asura_WiiThreadTypes.h).
struct OSThread;
int OSCreateThread(OSThread *pxThread, void *(*pfnFunction)(void *), void *pvParam, void *pvStack,
                   unsigned long ulStackSize, long lPriority, unsigned short usAttribute);
long OSResumeThread(OSThread *pxThread);
void OSYieldThread(void);
OSThread *OSGetCurrentThread(void);

// System (IPL) font.
typedef struct OSFontHeader {
    unsigned short fontType;
    unsigned short firstChar;
    unsigned short lastChar;
    unsigned short invalChar;
    unsigned short ascent;
    unsigned short descent;
    unsigned short width;
    unsigned short leading;
    unsigned short cellWidth;
    unsigned short cellHeight;
    unsigned long sheetSize;
    unsigned short sheetFormat;
    unsigned short sheetColumn;
    unsigned short sheetRow;
    unsigned short sheetWidth;
    unsigned short sheetHeight;
    unsigned short widthTable;
    unsigned long sheetImage;
    unsigned long sheetFullSize;
    unsigned char c0;
    unsigned char c1;
    unsigned char c2;
    unsigned char c3;
} OSFontHeader;
unsigned short OSGetFontEncode(void);
int OSInitFont(OSFontHeader *pxFontData);
char *OSGetFontTexture(const char *pcString, void **ppvImage, long *plX, long *plY, long *plWidth);
}

// Bus clock (from the boot info) and tick conversion.
#define OS_BUS_CLOCK (*(unsigned long *)0x800000F8)
#define OS_TIMER_CLOCK (OS_BUS_CLOCK / 4)
#define OSTicksToMilliseconds(ticks) ((ticks) / (OS_TIMER_CLOCK / 1000))

extern "C" {
void DCInvalidateRange(void *pvStart, unsigned long ulBytes);
int OSDisableInterrupts(void);
int OSEnableInterrupts(void);
int OSJoinThread(OSThread *pxThread, void **ppvValue);
void OSShutdownSystem(void);
}

#endif
