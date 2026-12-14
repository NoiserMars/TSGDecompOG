// Wii NAND save layer. Files are read / written directly or async through NAND callbacks; unaligned data is bounced
// through a 32-byte aligned buffer. Every NAND result is checked for a corrupt file system.
// Also here: the banner (title, description, banner and icon textures), home directory listing and space check.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Wii_NAND.h"
#include "RVL_NAND.h"
#include "RVL_TPL.h"
#include "Asura_FileAccess.h"
#include "Asura_Mem.h"
#include "MSL_string.h"

extern "C" void *memalign(unsigned long alignment, unsigned long size);

// The file's memory-management static.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Wii_NAND_WriteFileData Asura_Wii_NAND::s_xWriteFileData;
Asura_Wii_NAND_ReadFileData Asura_Wii_NAND::s_xReadFileData;
char Asura_Wii_NAND::s_acNandSafeOpenCopyBuffer[16384] __attribute__((aligned(32)));
char Asura_Wii_NAND::s_acNandIOBuffer[16384];
char Asura_Wii_NAND::s_acDirectoryReadBuffer[416];
char *Asura_Wii_NAND::s_aszFilenames[32];
static NANDCommandBlock g_xCommandBlock;
#pragma opt_propagation off
#pragma opt_generateconditionalassignments off
#pragma opt_rebuildconditionals off
static NANDBanner g_xBanner __attribute__((aligned(32)));
volatile ASURA_WII_NAND_STATE Asura_Wii_NAND::s_eState;
unsigned int Asura_Wii_NAND::s_uNumFilenames;
void (*Asura_Wii_NAND::s_pfnNANDCorruptCallback)();

// A corrupt file system in any NAND result is reported through the corruption callback.
static inline void CheckForCorruption(long iResult)
{
    if (iResult == NAND_RESULT_CORRUPT && Asura_Wii_NAND::s_pfnNANDCorruptCallback)
        Asura_Wii_NAND::s_pfnNANDCorruptCallback();
}

static inline void HandleReadError(long iResult, NANDCommandBlock *pxCommandBlock)
{
    CheckForCorruption(iResult);
    NANDCommandBlock *pxBlock = pxCommandBlock;
    if (pxBlock)
        NANDCloseAsync(&Asura_Wii_NAND::s_xReadFileData.m_xFileInfo, Asura_Wii_NAND::ReadCallback_CloseError, pxBlock);
    else
        Asura_Wii_NAND::s_eState = ASURA_WII_NAND_ERROR;
}

static inline void ChangeToHomeDir()
{
    char acHomeDir[64] = {0};
    CheckForCorruption(NANDGetHomeDir(acHomeDir));
    CheckForCorruption(NANDChangeDir(acHomeDir));
}

// Reads a whole TPL file and copies its first texture's image into the banner.
static inline bool LoadBannerTexture(const char *szTexture, void *pvDestination, unsigned long uSize)
{
    int iFileHandle = Asura_FileAccess::Open(szTexture, false);
    if (iFileHandle == -1)
        return false;
    unsigned int uFileSize = (Asura_FileAccess::Platform_GetFileSize(iFileHandle) + 31) & ~31;
    TPLPalette *pxPalette = (TPLPalette *)memalign(32, uFileSize);
    Asura_FileAccess::ReadData(iFileHandle, pxPalette, uFileSize, false);
    Asura_FileAccess::Close(iFileHandle, 0);
    TPLBind(pxPalette);
    Asura_Mem::Platform_Copy(pvDestination, TPLGet(pxPalette, 0)->textureHeader->data, uSize);
    free(pxPalette);
    return true;
}

// The banner and icon textures loaded into the banner, and the icon animation speed set.
static inline bool SetupBannerTextures(const char *szBannerTexture, const char *szIconTexture)
{
    if (!LoadBannerTexture(szBannerTexture, g_xBanner.bannerTexture, sizeof(g_xBanner.bannerTexture)))
        return false;
    if (!LoadBannerTexture(szIconTexture, g_xBanner.iconTexture[0], sizeof(g_xBanner.iconTexture[0])))
        return false;
    NANDSetIconSpeed(&g_xBanner, 0, NAND_BANNER_ICON_ANIM_SPEED_END);
    return true;
}

void Asura_Wii_NAND::Initialise()
{
}

void Asura_Wii_NAND::Shutdown()
{
}

void Asura_Wii_NAND::ReadCallback_CloseError(long, NANDCommandBlock *)
{
    s_eState = ASURA_WII_NAND_ERROR;
}

bool Asura_Wii_NAND::ReadFile(const char *szFilename, void *pvBuffer, unsigned int uBufferSize, bool bBuffered)
{
    if (IsBusy())
        return false;
    if (bBuffered) {
        s_xReadFileData.m_pcBuffer = (char *)pvBuffer;
        strncpy(s_xReadFileData.m_szFilename, szFilename, 13);
        s_xReadFileData.m_uBufferSize = uBufferSize;
        s_eState = ASURA_WII_NAND_READ;
        long iOpenResult = NANDOpenAsync(szFilename, &s_xReadFileData.m_xFileInfo, NAND_ACCESS_READ,
                                         ReadCallback_GetLength, &g_xCommandBlock);
        if (iOpenResult == NAND_RESULT_OK)
            return true;
        HandleReadError(iOpenResult, 0);
        return false;
    }
    NANDFileInfo xNandInfo;
    long iOpenResult = NANDOpen(szFilename, &xNandInfo, NAND_ACCESS_READ);
    if (iOpenResult != NAND_RESULT_OK) {
        CheckForCorruption(iOpenResult);
        return false;
    }
    unsigned long uFileLength = 0;
    long iLengthResult = NANDGetLength(&xNandInfo, &uFileLength);
    if (iLengthResult != NAND_RESULT_OK)
        return false;
    if (uFileLength > uBufferSize) {
        long iResult = NANDClose(&xNandInfo);
        CheckForCorruption(iResult);
        return false;
    }
    unsigned int uBytesToRead;
    bool bSuccess = false;
    if (((unsigned int)pvBuffer & 31) == 0) {
        long iReadResult = NANDRead(&xNandInfo, pvBuffer, (uFileLength + 31) & ~31);
        if (iReadResult == uFileLength)
            bSuccess = true;
        else
            CheckForCorruption(iReadResult);
    } else {
        unsigned int uPosition = 0;
        unsigned long uBytesRemaining = uFileLength;
        while (uBytesRemaining) {
            if (uBytesRemaining > 16384) uBytesToRead = 16384; else uBytesToRead = uBytesRemaining;
            long iReadResult = NANDRead(&xNandInfo, s_acNandIOBuffer, (uBytesToRead + 31) & ~31);
            if (iReadResult != uBytesToRead) {
                CheckForCorruption(iReadResult);
                break;
            }
            memcpy((char *)pvBuffer + uPosition, s_acNandIOBuffer, uBytesToRead);
            uPosition += uBytesToRead;
            uBytesRemaining -= uBytesToRead;
        }
        bSuccess = uBytesRemaining == 0;
    }
    long iResult = NANDClose(&xNandInfo);
    CheckForCorruption(iResult);
    return bSuccess;
}

void Asura_Wii_NAND::ReadCallback_GetLength(long iResult, NANDCommandBlock *pxCommandBlock)
{
    if (iResult != NAND_RESULT_OK) {
        HandleReadError(iResult, pxCommandBlock);
        return;
    }
    CheckForCorruption(NANDGetLengthAsync(&s_xReadFileData.m_xFileInfo, &s_xReadFileData.m_uBytesRemaining,
                                          ReadCallback_Read, pxCommandBlock));
}

void Asura_Wii_NAND::ReadCallback_Read(long iResult, NANDCommandBlock *pxCommandBlock)
{
    if (iResult < 0) {
        HandleReadError(iResult, pxCommandBlock);
        return;
    }
    unsigned long uFileLength = s_xReadFileData.m_uBytesRemaining;
    unsigned int uBufferSize = s_xReadFileData.m_uBufferSize;
    if (iResult >= 0 && uFileLength <= uBufferSize) {
        char *pcData = s_xReadFileData.m_pcBuffer;
        if (((unsigned int)pcData & 31) == 0) {
            CheckForCorruption(NANDReadAsync(&s_xReadFileData.m_xFileInfo, pcData, (uFileLength + 31) & ~31,
                                             ReadCallback_Close, pxCommandBlock));
        } else {
            unsigned int uBytesToRead; if (uFileLength > 16384) uBytesToRead = 16384; else uBytesToRead = uFileLength;
            unsigned int uAlignedBytesToRead = (uBytesToRead + 31) & ~31;
            bool bContinue = uFileLength > uAlignedBytesToRead;
            NANDCallback pfnNext;
            if (bContinue) pfnNext = ReadCallback_ReadBuffered; else pfnNext = ReadCallback_CloseBuffered;
            CheckForCorruption(NANDReadAsync(&s_xReadFileData.m_xFileInfo, s_acNandIOBuffer, uAlignedBytesToRead,
                                             pfnNext,
                                             pxCommandBlock));
        }
    } else {
        CheckForCorruption(NANDCloseAsync(&s_xReadFileData.m_xFileInfo, ReadCallback_Finish, pxCommandBlock));
    }
}

void Asura_Wii_NAND::ReadCallback_ReadBuffered(long iResult, NANDCommandBlock *pxCommandBlock)
{
    if (iResult <= 0) {
        HandleReadError(iResult, pxCommandBlock);
        return;
    }
    memcpy(s_xReadFileData.m_pcBuffer, s_acNandIOBuffer, iResult);
    s_xReadFileData.m_pcBuffer += iResult;
    unsigned int uBytesToRead = s_xReadFileData.m_uBytesRemaining -= iResult;
    if (uBytesToRead > 16384)
        uBytesToRead = 16384;
    unsigned int uAlignedBytesToRead = (uBytesToRead + 31) & ~31;
    bool bContinue = s_xReadFileData.m_uBytesRemaining > uAlignedBytesToRead;
    NANDCallback pfnNext;
    if (bContinue) pfnNext = ReadCallback_ReadBuffered; else pfnNext = ReadCallback_CloseBuffered;
    CheckForCorruption(NANDReadAsync(&s_xReadFileData.m_xFileInfo, s_acNandIOBuffer, uAlignedBytesToRead,
                                     pfnNext,
                                     pxCommandBlock));
}

void Asura_Wii_NAND::ReadCallback_Close(long iResult, NANDCommandBlock *pxCommandBlock)
{
    if (iResult != s_xReadFileData.m_uBytesRemaining) {
        HandleReadError(iResult, pxCommandBlock);
        return;
    }
    CheckForCorruption(NANDCloseAsync(&s_xReadFileData.m_xFileInfo, ReadCallback_Finish, pxCommandBlock));
}

void Asura_Wii_NAND::ReadCallback_CloseBuffered(long iResult, NANDCommandBlock *pxCommandBlock)
{
    if (iResult != s_xReadFileData.m_uBytesRemaining) {
        HandleReadError(iResult, pxCommandBlock);
        return;
    }
    memcpy(s_xReadFileData.m_pcBuffer, s_acNandIOBuffer, iResult);
    CheckForCorruption(NANDCloseAsync(&s_xReadFileData.m_xFileInfo, ReadCallback_Finish, pxCommandBlock));
}

void Asura_Wii_NAND::ReadCallback_Finish(long iResult, NANDCommandBlock *)
{
    if (iResult != NAND_RESULT_OK) {
        CheckForCorruption(iResult);
        s_eState = ASURA_WII_NAND_ERROR;
    } else {
        s_eState = ASURA_WII_NAND_IDLE;
    }
}

bool Asura_Wii_NAND::WriteFile(const char *szFilename, const void *pvData, unsigned int uSize, bool bOverwrite,
                               bool bAsync)
{
    if (IsBusy())
        return false;
    if (bAsync) {
        s_xWriteFileData.m_pcData = (char *)pvData;
        s_xWriteFileData.m_bOverwrite = bOverwrite;
        strncpy(s_xWriteFileData.m_szFilename, szFilename, 13);
        s_xWriteFileData.m_uDataSize = uSize;
        s_eState = ASURA_WII_NAND_WRITE;
        long iCreateResult = NANDCreateAsync(szFilename, 48, 0, WriteCallback_Open, &g_xCommandBlock);
        if (iCreateResult == NAND_RESULT_OK)
            return true;
        if (iCreateResult == NAND_RESULT_CORRUPT && s_pfnNANDCorruptCallback) {
            s_pfnNANDCorruptCallback();
            return false;
        }
        s_eState = ASURA_WII_NAND_IDLE;
        return false;
    }
    long iCreateResult = NANDCreate(szFilename, 48, 0);
    if (iCreateResult == NAND_RESULT_EXISTS) {
        if (!bOverwrite)
            return false;
    } else {
        if (iCreateResult == NAND_RESULT_CORRUPT && s_pfnNANDCorruptCallback) {
            s_pfnNANDCorruptCallback();
            return false;
        }
        if (iCreateResult != NAND_RESULT_OK)
            return false;
    }
    NANDFileInfo xFileInfo;
    long iOpenResult = NANDSafeOpen(szFilename, &xFileInfo, NAND_ACCESS_WRITE, s_acNandSafeOpenCopyBuffer, 16384);
    if (iOpenResult != NAND_RESULT_OK) {
        CheckForCorruption(iOpenResult);
        return false;
    }
    bool bSuccess = false;
    if (((unsigned int)pvData & 31) == 0) {
        long iWriteResult = NANDWrite(&xFileInfo, pvData, uSize);
        if (iWriteResult == uSize) {
            bSuccess = true;
        } else if (iWriteResult == NAND_RESULT_CORRUPT && s_pfnNANDCorruptCallback) {
            s_pfnNANDCorruptCallback();
            return false;
        }
    } else {
        unsigned int uBytesToWrite;
        unsigned int uPosition = 0;
        unsigned int uBytesRemaining = uSize;
        while (uBytesRemaining) {
            if (uBytesRemaining > 16384) uBytesToWrite = 16384; else uBytesToWrite = uBytesRemaining;
            memcpy(s_acNandIOBuffer, (const char *)pvData + uPosition, uBytesToWrite);
            long iWriteResult = NANDWrite(&xFileInfo, s_acNandIOBuffer, uBytesToWrite);
            if (iWriteResult != uBytesToWrite) {
                CheckForCorruption(iWriteResult);
                break;
            }
            uPosition += uBytesToWrite;
            uBytesRemaining -= uBytesToWrite;
        }
        bSuccess = uBytesRemaining == 0;
    }
    CheckForCorruption(NANDSafeClose(&xFileInfo));
    return bSuccess;
}

void Asura_Wii_NAND::WriteCallback_Open(long iResult, NANDCommandBlock *pxCommandBlock)
{
    if (iResult == NAND_RESULT_EXISTS) {
        if (!s_xWriteFileData.m_bOverwrite)
            return;
    } else if (iResult != NAND_RESULT_OK) {
        CheckForCorruption(iResult);
        return;
    }
    CheckForCorruption(NANDSafeOpenAsync(s_xWriteFileData.m_szFilename, &s_xWriteFileData.m_xFileInfo, NAND_ACCESS_RW,
                                         s_acNandSafeOpenCopyBuffer, 16384, WriteCallback_Write, pxCommandBlock));
}

void Asura_Wii_NAND::WriteCallback_Write(long iResult, NANDCommandBlock *pxCommandBlock)
{
    if (iResult == NAND_RESULT_CORRUPT && s_pfnNANDCorruptCallback) {
        s_pfnNANDCorruptCallback();
        return;
    }
    char *pcData = s_xWriteFileData.m_pcData;
    if (((unsigned int)pcData & 31) == 0) {
        CheckForCorruption(NANDWriteAsync(&s_xWriteFileData.m_xFileInfo, pcData, s_xWriteFileData.m_uDataSize,
                                          WriteCallback_Close, pxCommandBlock));
        return;
    }
    unsigned int uBytesToWrite = s_xWriteFileData.m_uDataSize;
    if (uBytesToWrite > 16384)
        uBytesToWrite = 16384;
    memcpy(s_acNandIOBuffer, pcData, uBytesToWrite);
    s_xWriteFileData.m_pcData += uBytesToWrite;
    s_xWriteFileData.m_uDataSize -= uBytesToWrite;
    bool bContinue = s_xWriteFileData.m_uDataSize != 0;
    NANDCallback pfnNext;
    if (bContinue) pfnNext = WriteCallback_Write; else pfnNext = WriteCallback_Close;
    CheckForCorruption(NANDWriteAsync(&s_xWriteFileData.m_xFileInfo, s_acNandIOBuffer, uBytesToWrite,
                                      pfnNext, pxCommandBlock));
}

void Asura_Wii_NAND::WriteCallback_Close(long iResult, NANDCommandBlock *pxCommandBlock)
{
    if (iResult == NAND_RESULT_CORRUPT && s_pfnNANDCorruptCallback) {
        s_pfnNANDCorruptCallback();
        return;
    }
    CheckForCorruption(NANDSafeCloseAsync(&s_xWriteFileData.m_xFileInfo, WriteCallback_Finish, pxCommandBlock));
}

void Asura_Wii_NAND::WriteCallback_Finish(long iResult, NANDCommandBlock *)
{
    if (iResult == NAND_RESULT_CORRUPT && s_pfnNANDCorruptCallback) {
        s_pfnNANDCorruptCallback();
        return;
    }
    s_eState = ASURA_WII_NAND_IDLE;
}

bool Asura_Wii_NAND::WriteBanner(const wchar_t *wszTitle, const wchar_t *wszDesc, const char *szBannerTexture,
                                 const char *szIconTexture, bool bAsync)
{
    ChangeToHomeDir();
    Asura_Mem::Platform_Set(&g_xBanner, 0, sizeof(NANDBanner));
    NANDInitBanner(&g_xBanner, NAND_BANNER_FLAG_NOTCOPY, wszTitle, wszDesc);
    if (!SetupBannerTextures(szBannerTexture, szIconTexture))
        return false;
    return WriteFile(szBANNER_FILENAME, &g_xBanner,
                     sizeof(g_xBanner) - sizeof(g_xBanner.iconTexture) + sizeof(g_xBanner.iconTexture[0]), true, bAsync);
}

unsigned int Asura_Wii_NAND::CheckAvailableSpaceBlocks(unsigned int uBlocks, unsigned int uInodes)
{
    ChangeToHomeDir();
    if (GetFileSize(szBANNER_FILENAME) < 0) {
        uInodes += 1;
        uBlocks += 2;
    }
    unsigned long uAnswer = 0;
    CheckForCorruption(NANDCheck(uBlocks, uInodes, &uAnswer));
    return uAnswer;
}

bool Asura_Wii_NAND::DoesBannerExist()
{
    ChangeToHomeDir();
    return GetFileSize(szBANNER_FILENAME) >= 0;
}

int Asura_Wii_NAND::GetFileSize(const char *szFilename)
{
    NANDFileInfo xNandInfo;
    if (NANDOpen(szFilename, &xNandInfo, NAND_ACCESS_READ) != NAND_RESULT_OK)
        return -1;
    unsigned long uLength = 0;
    long iLengthResult = NANDGetLength(&xNandInfo, &uLength);
    CheckForCorruption(NANDClose(&xNandInfo));
    if (iLengthResult == NAND_RESULT_OK)
        return uLength;
    return -1;
}

unsigned int Asura_Wii_NAND::ReadHomeDir()
{
    char acHomeDir[64] = {0};
    if (NANDGetHomeDir(acHomeDir) != NAND_RESULT_OK)
        return 0;
    if (NANDReadDir(acHomeDir, 0, (unsigned long *)&s_uNumFilenames) != NAND_RESULT_OK)
        return 0;
    if (s_uNumFilenames > 32)
        return 0;
    if (NANDReadDir(acHomeDir, s_acDirectoryReadBuffer, (unsigned long *)&s_uNumFilenames) != NAND_RESULT_OK)
        return 0;
    unsigned int i;
    unsigned int uNumFilenames = s_uNumFilenames;
    char *pcName = s_acDirectoryReadBuffer;
    for (i = 0; i < uNumFilenames; i++) {
        s_aszFilenames[i] = pcName;
        pcName += strlen(pcName) + 1;
    }
    return s_uNumFilenames;
}

char *Asura_Wii_NAND::GetFilenameInHomeDir(unsigned int uIndex)
{
    if (uIndex < s_uNumFilenames)
        return s_aszFilenames[uIndex];
    return 0;
}

bool Asura_Wii_NAND::DeleteFile(const char *szFilename)
{
    if (IsBusy())
        return false;
    return NANDDelete(szFilename) == NAND_RESULT_OK;
}
