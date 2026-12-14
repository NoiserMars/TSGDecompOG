#ifndef ASURA_WII_NAND_H
#define ASURA_WII_NAND_H

// Wii NAND save layer: reads and writes the game's save files and banner in the console's flash memory.

#include "RVL_NAND.h"

// Async write in progress: file, name, data still to write, and whether an existing file is overwritten.
class Asura_Wii_NAND_WriteFileData {
public:
    NANDFileInfo m_xFileInfo;                   // 0x00
    char m_szFilename[13];                      // 0x8C
    char *m_pcData;                             // 0x9C
    unsigned int m_uDataSize;                   // 0xA0
    bool m_bOverwrite;                          // 0xA4
};

// Async read in progress: file, name, destination buffer and size, bytes left.
class Asura_Wii_NAND_ReadFileData {
public:
    NANDFileInfo m_xFileInfo;                   // 0x00
    char m_szFilename[13];                      // 0x8C
    char *m_pcBuffer;                           // 0x9C
    unsigned int m_uBufferSize;                 // 0xA0
    unsigned long m_uBytesRemaining;            // 0xA4
};

static const char szBANNER_FILENAME[] = "banner.bin";

// NAND layer state. A read or write stays in progress until it returns to idle.
enum ASURA_WII_NAND_STATE {
    ASURA_WII_NAND_IDLE = 0,
    ASURA_WII_NAND_READ = 1,
    ASURA_WII_NAND_WRITE = 2,
    ASURA_WII_NAND_ERROR = 3   // set when closing a file after a read fails
};
//-----------------------------------------------------------------------------
// Purpose: Async NAND file and save-banner reads / writes through callbacks. Also lists the files in the game's
//          home directory and checks free space.
//-----------------------------------------------------------------------------
class Asura_Wii_NAND {
public:
    static void Initialise();
    static void Shutdown();
    static void ReadCallback_CloseError(long iResult, NANDCommandBlock *pxCommandBlock);
    static bool ReadFile(const char *szFilename, void *pvBuffer, unsigned int uBufferSize, bool bBuffered);
    static void ReadCallback_GetLength(long iResult, NANDCommandBlock *pxCommandBlock);
    static void ReadCallback_Read(long iResult, NANDCommandBlock *pxCommandBlock);
    static void ReadCallback_ReadBuffered(long iResult, NANDCommandBlock *pxCommandBlock);
    static void ReadCallback_Close(long iResult, NANDCommandBlock *pxCommandBlock);
    static void ReadCallback_CloseBuffered(long iResult, NANDCommandBlock *pxCommandBlock);
    static void ReadCallback_Finish(long iResult, NANDCommandBlock *pxCommandBlock);
    static bool WriteFile(const char *szFilename, const void *pvData, unsigned int uSize, bool bOverwrite, bool bAsync);
    static void WriteCallback_Open(long iResult, NANDCommandBlock *pxCommandBlock);
    static void WriteCallback_Write(long iResult, NANDCommandBlock *pxCommandBlock);
    static void WriteCallback_Close(long iResult, NANDCommandBlock *pxCommandBlock);
    static void WriteCallback_Finish(long iResult, NANDCommandBlock *pxCommandBlock);
    static bool WriteBanner(const wchar_t *wszTitle, const wchar_t *wszDesc, const char *szBannerTexture,
                            const char *szIconTexture, bool bAsync);
    static unsigned int CheckAvailableSpaceBlocks(unsigned int uBlocks, unsigned int uInodes);
    static bool DoesBannerExist();
    static int GetFileSize(const char *szFilename);
    static unsigned int ReadHomeDir();
    static char *GetFilenameInHomeDir(unsigned int uIndex);
    static bool DeleteFile(const char *szFilename);

    // A write is tested before a read.
    static bool IsWriting() { return s_eState == ASURA_WII_NAND_WRITE; }
    static bool IsReading() { return s_eState == ASURA_WII_NAND_READ; }
    static bool IsBusy() { return IsWriting() || IsReading(); }
    static bool HasError() { return s_eState == ASURA_WII_NAND_ERROR; }

    static Asura_Wii_NAND_WriteFileData s_xWriteFileData;
    static Asura_Wii_NAND_ReadFileData s_xReadFileData;
    // NOTE: volatile; the NAND callbacks change it while the game runs.
    static volatile ASURA_WII_NAND_STATE s_eState;
    static char s_acNandSafeOpenCopyBuffer[16384];
    static char s_acNandIOBuffer[16384];
    static char s_acDirectoryReadBuffer[416];
    static char *s_aszFilenames[32];
    static unsigned int s_uNumFilenames;
    static void (*s_pfnNANDCorruptCallback)();                // called when the save data is corrupt
};

#endif
