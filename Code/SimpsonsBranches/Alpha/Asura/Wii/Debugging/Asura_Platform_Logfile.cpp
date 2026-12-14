// Wii debug output. printf-style text appended to a log file (or the file cleared); OSReport behind a mutex. The
// "Simple" variants match the plain ones in this build.
#include "Asura_WiiThreadTypes_Prototype.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "MSL_stdarg.h"

extern "C" {
typedef struct _FILE FILE;
FILE *fopen(const char *pcFilename, const char *pcMode);
int fprintf(FILE *pxFile, const char *pcFormat, ...);
int fclose(FILE *pxFile);
int vsnprintf(char *pcBuffer, unsigned long uSize, const char *pcFormat, va_list xArgs);
void OSReport(const char *pcMessage, ...);
}

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Keeps debugger output from different threads apart.
static Asura_Mutex g_xOSReportMutex;

void __Asura_LogfileOutput(const char *szFilename, const char *string, ...)
{
    int iNumChars;
    char szBuffer[1024];
    va_list xArgs;
    va_start(xArgs, string);
    iNumChars = vsnprintf(szBuffer, 1023, string, xArgs);
    if (iNumChars == -1)
        szBuffer[1023] = 0;
    FILE *pxFile = fopen(szFilename, "a");
    if (pxFile) {
        fprintf(pxFile, szBuffer);
        fclose(pxFile);
    }
}

void __Asura_SimpleLogfileClear(const char *szFilename)
{
    FILE *pxFile = fopen(szFilename, "w");
    if (pxFile)
        fclose(pxFile);
}

void __Asura_SimpleLogfileOutput(const char *szFilename, const char *string, ...)
{
    int iNumChars;
    char szBuffer[1024];
    va_list xArgs;
    va_start(xArgs, string);
    iNumChars = vsnprintf(szBuffer, 1023, string, xArgs);
    if (iNumChars == -1)
        szBuffer[1023] = 0;
    FILE *pxFile = fopen(szFilename, "a");
    if (pxFile) {
        fprintf(pxFile, szBuffer);
        fclose(pxFile);
    }
}

void __Asura_OutputToDebugger(const char *__szFormat, ...)
{
    char buffer[1024];
    va_list xArgs;
    va_start(xArgs, __szFormat);
    if (vsnprintf(buffer, 1023, __szFormat, xArgs) == -1)
        buffer[1023] = 0;
    g_xOSReportMutex.Lock();
    OSReport(buffer);
    g_xOSReportMutex.Unlock();
}
