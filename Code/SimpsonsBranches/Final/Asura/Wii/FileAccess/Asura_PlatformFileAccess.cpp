// Wii platform file access. Two file handles, each reading through its own 32 KB buffer with async DVD reads; the
// disc status is polled until the callback reports completion. Platform_FileExists and Platform_GetFileSize(int)
// answer queries by name and by handle.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_FileAccess.h"
#include "Asura_PlatformFileAccessUtils.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Mem.h"
#include "MSL_string.h"
#include "RVL_OS.h"
#include "RVL_DVD.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

char *g_apcFileBuffer[2];
unsigned int g_auPositionInBuffer[2];
unsigned int g_auBufferPositionInFile[2];
unsigned int g_auBytesToEnd[2];
DVDFileInfo g_axFileInfo[2];

static bool s_bDVDCmdResultValid;
static long s_iDVDCmdResult;

static void DVDCallbackFunction(long iResult, DVDFileInfo *pxFileInfo)
{
    s_bDVDCmdResultValid = true;
    s_iDVDCmdResult = iResult;
}

void Asura_FileAccess::Platform_Initialise()
{
    DVDSetAutoFatalMessaging(1);
    for (int i = 0; i < 2; i++)
        g_apcFileBuffer[i] = (char *)memalign(32, 0x8000);
}

void Asura_FileAccess::Platform_Shutdown()
{
    for (int i = 0; i < 2; i++)
        free(g_apcFileBuffer[i]);
}

bool Asura_FileAccess::Platform_SkipUncompressedData(int iFileHandle, unsigned int uNumBytes)
{
    if (uNumBytes < 0x8000 - g_auPositionInBuffer[iFileHandle]) {
        g_auPositionInBuffer[iFileHandle] += uNumBytes;
        return true;
    }

    unsigned int iBytesRemaining = uNumBytes - (0x8000 - g_auPositionInBuffer[iFileHandle]);
    if (iBytesRemaining >= 0x8000) {
        unsigned int uBlocksToSkip = iBytesRemaining & ~0x7fff;
        s_bDVDCmdResultValid = false;
        DVDSeekAsyncPrio(&g_axFileInfo[iFileHandle], uBlocksToSkip, DVDCallbackFunction, 2);
        while (!s_bDVDCmdResultValid)
            Asura_PlatformFileAccessUtils::CheckDiscStatus(0);
        if (s_iDVDCmdResult >= 0) {
            g_auBytesToEnd[iFileHandle] -= uBlocksToSkip;
            g_auBufferPositionInFile[iFileHandle] += uBlocksToSkip;
            iBytesRemaining -= uBlocksToSkip;
        } else {
            return false;
        }
    }

    if (g_auBytesToEnd[iFileHandle] < 0x8000) {
        s_bDVDCmdResultValid = false;
        DVDReadAsyncPrio(&g_axFileInfo[iFileHandle], g_apcFileBuffer[iFileHandle], g_auBytesToEnd[iFileHandle],
                         g_auBufferPositionInFile[iFileHandle], DVDCallbackFunction, 2);
        while (!s_bDVDCmdResultValid)
            Asura_PlatformFileAccessUtils::CheckDiscStatus(0);
        if (s_iDVDCmdResult >= 0) {
            g_auBufferPositionInFile[iFileHandle] += g_auBytesToEnd[iFileHandle];
        } else {
            return false;
        }
    } else {
        s_bDVDCmdResultValid = false;
        DVDReadAsyncPrio(&g_axFileInfo[iFileHandle], g_apcFileBuffer[iFileHandle], 0x8000,
                         g_auBufferPositionInFile[iFileHandle], DVDCallbackFunction, 2);
        while (!s_bDVDCmdResultValid)
            Asura_PlatformFileAccessUtils::CheckDiscStatus(0);
        if (s_iDVDCmdResult >= 0) {
            g_auBufferPositionInFile[iFileHandle] += 0x8000;
        } else {
            return false;
        }
    }

    g_auBytesToEnd[iFileHandle] -= 0x8000;
    g_auPositionInBuffer[iFileHandle] = iBytesRemaining;
    return true;
}

bool Asura_FileAccess::Platform_Open(int fileHandle, const char *filename)
{
    char szNewFileName[256];
    strcpy(szNewFileName, filename);
    for (int i = 0; szNewFileName[i]; i++) {
        if (szNewFileName[i] == '\\')
            szNewFileName[i] = '/';
    }

    if (DVDOpen(szNewFileName, &g_axFileInfo[fileHandle])) {
        OSReport("Opening %s with handle %i\n", filename, fileHandle);
        g_auBytesToEnd[fileHandle] = (g_axFileInfo[fileHandle].length + 31) & ~31;
        if (g_auBytesToEnd[fileHandle] < 0x8000) {
            s_bDVDCmdResultValid = false;
            DVDReadAsyncPrio(&g_axFileInfo[fileHandle], g_apcFileBuffer[fileHandle], g_auBytesToEnd[fileHandle], 0,
                             DVDCallbackFunction, 2);
            while (!s_bDVDCmdResultValid)
                Asura_PlatformFileAccessUtils::CheckDiscStatus(0);
            if (s_iDVDCmdResult >= 0) {
                g_auBufferPositionInFile[fileHandle] = g_auBytesToEnd[fileHandle];
                g_auBytesToEnd[fileHandle] = 0;
            } else {
                return false;
            }
        } else {
            s_bDVDCmdResultValid = false;
            DVDReadAsyncPrio(&g_axFileInfo[fileHandle], g_apcFileBuffer[fileHandle], 0x8000, 0, DVDCallbackFunction, 2);
            while (!s_bDVDCmdResultValid)
                Asura_PlatformFileAccessUtils::CheckDiscStatus(0);
            if (s_iDVDCmdResult >= 0) {
                g_auBufferPositionInFile[fileHandle] = 0x8000;
                g_auBytesToEnd[fileHandle] -= 0x8000;
            } else {
                return false;
            }
        }
        g_auPositionInBuffer[fileHandle] = 0;
        return true;
    }
    return false;
}

bool Asura_FileAccess::Platform_Close(int fileHandle)
{
    OSReport("Closing filehandle %i\n", fileHandle);
    DVDClose(&g_axFileInfo[fileHandle]);
    return true;
}

bool Asura_FileAccess::Platform_ReadData(int iFileHandle, void *pvDestination, unsigned int uNumBytes)
{
    unsigned int iBytesRemaining = uNumBytes;
    unsigned int uReadBytes = 0x8000 - g_auPositionInBuffer[iFileHandle];
    char *src = g_apcFileBuffer[iFileHandle] + g_auPositionInBuffer[iFileHandle];
    char *dest = (char *)pvDestination;

    while (uNumBytes >= uReadBytes) {
        memcpy(dest, src, uReadBytes);
        dest += uReadBytes;
        uNumBytes -= uReadBytes;
        if (g_auBytesToEnd[iFileHandle] < 0x8000) {
            s_bDVDCmdResultValid = false;
            DVDReadAsyncPrio(&g_axFileInfo[iFileHandle], g_apcFileBuffer[iFileHandle], g_auBytesToEnd[iFileHandle],
                             g_auBufferPositionInFile[iFileHandle], DVDCallbackFunction, 2);
            while (!s_bDVDCmdResultValid)
                Asura_PlatformFileAccessUtils::CheckDiscStatus(0);
            if (s_iDVDCmdResult >= 0) {
                g_auBufferPositionInFile[iFileHandle] += g_auBytesToEnd[iFileHandle];
            } else {
                return false;
            }
        } else {
            s_bDVDCmdResultValid = false;
            DVDReadAsyncPrio(&g_axFileInfo[iFileHandle], g_apcFileBuffer[iFileHandle], 0x8000,
                             g_auBufferPositionInFile[iFileHandle], DVDCallbackFunction, 2);
            while (!s_bDVDCmdResultValid)
                Asura_PlatformFileAccessUtils::CheckDiscStatus(0);
            if (s_iDVDCmdResult >= 0) {
                g_auBufferPositionInFile[iFileHandle] += 0x8000;
            } else {
                return false;
            }
        }
        g_auBytesToEnd[iFileHandle] -= 0x8000;
        uReadBytes = 0x8000;
        g_auPositionInBuffer[iFileHandle] = 0;
        src = g_apcFileBuffer[iFileHandle];
    }

    if (uNumBytes) {
        memcpy(dest, src, uNumBytes);
        g_auPositionInBuffer[iFileHandle] += uNumBytes;
    }

    DCFlushRange(pvDestination, iBytesRemaining);
    return true;
}

bool Asura_FileAccess::Platform_FileExists(const char *pcFileName)
{
    char szFileName[256];
    strcpy(szFileName, pcFileName);
    for (int i = 0; szFileName[i]; i++) {
        if (szFileName[i] == '\\')
            szFileName[i] = '/';
    }
    return DVDConvertPathToEntrynum(szFileName) != -1;
}

unsigned int Asura_FileAccess::Platform_GetFileSize(int iFileHandle)
{
    return g_axFileInfo[iFileHandle].length;
}
