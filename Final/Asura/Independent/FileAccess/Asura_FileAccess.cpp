// File access: open, read, skip and close the game's files. Each open file gets a decoder wrapper (none, Huffman or
// zlib) picked from the Asura file header. ReadString maps the 0x00ffff00 marker to a null string.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_FileAccess.h"
#include "Asura_Handle.h"
#include "Asura_Huffman.h"
#include "Asura_Zlib.h"
#include "MSL_string.h"

unsigned int Asura_PrintfToBfr(char *pcBuffer, const char *pcFormat, unsigned int uSize, bool bTerminate, ...);

// Per-file decoder: the type the header selected, plus both decoders.
class Asura_DecoderWrapper {
public:
    Asura_DecoderWrapper() : m_iType(0) {}
    void Begin(int iType, int iFileHandle)
    {
        m_iType = iType;
        if (m_iType == 2) m_xZlibDecoder.Begin(iFileHandle);
        else if (m_iType == 1) m_xHuffmanDecoder.Begin(iFileHandle);
    }
    unsigned int Decompress(void *pvDest, unsigned int uNumBytes)
    {
        if (m_iType == 2) return m_xZlibDecoder.Decompress(pvDest, uNumBytes);
        else if (m_iType == 1) return m_xHuffmanDecoder.Decompress(pvDest, uNumBytes);
        return 0;
    }
    bool IsActive() const { return m_iType != 0; }
    void End()
    {
        if (m_iType == 2) m_xZlibDecoder.End();
        else if (m_iType == 1) m_xHuffmanDecoder.End();
        m_iType = 0;
    }

    int m_iType;
    Asura_Huffman_Decoder m_xHuffmanDecoder;
    Asura_Zlib_Decoder m_xZlibDecoder;
};
typedef char AsuraDecoderWrapperSize[sizeof(Asura_DecoderWrapper) == 456 ? 1 : -1];

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Handle_List *Asura_FileAccess::HandleList;
bool Asura_FileAccess::s_abFileIsRaw[2];

static unsigned int g_auFilePosition[2];
static Asura_DecoderWrapper g_axDecompressors[2];
static char g_aszFilenames[2][256];

// NOTE: Asura_Handle_List's destructor and ReleaseHandle are defined here, as in Asura_Corona_System.cpp.
inline Asura_Handle_List::~Asura_Handle_List() { delete[] List; }
inline void Asura_Handle_List::ReleaseHandle(int handle) {
    if(Position>0 && handle!=-1) List[--Position]=handle;
}

void Asura_FileAccess::Initialise()
{
    HandleList = new Asura_Handle_List(2);
    Platform_Initialise();
}

void Asura_FileAccess::Shutdown()
{
    Platform_Shutdown();
    delete HandleList;
    HandleList = 0;
}

int Asura_FileAccess::Open(const char *szFilename, bool)
{
    int iFileHandle;
    bool success = HandleList->GetNewHandle(iFileHandle);

    if (!success)
    {
        return -1;
    }

    s_abFileIsRaw[iFileHandle] = false;

    if (!Platform_Open(iFileHandle, szFilename))
    {
        HandleList->ReleaseHandle(iFileHandle);
        return -1;
    }

    Asura_PrintfToBfr(g_aszFilenames[iFileHandle], "%s", 256, true, szFilename);
    g_axDecompressors[iFileHandle].m_iType = 0;
    g_auFilePosition[iFileHandle] = 0;

    return iFileHandle;
}

// Opens a file from memory under the name "memory file". The game never calls it.
int Asura_FileAccess::OpenFromMemory(const void *, unsigned int, bool)
{
    int iFileHandle;
    if (!HandleList->GetNewHandle(iFileHandle))
        return -1;
    Asura_PrintfToBfr(g_aszFilenames[iFileHandle], "memory file", 256, true);
    return iFileHandle;
}

bool Asura_FileAccess::ReadData(int iFileHandle, void *pvDest, int iNumBytes, bool bFailureHandledExternally)
{
    if (s_abFileIsRaw[iFileHandle])
    {
        if (iNumBytes <= 0)
        {
            return false;
        }
        if (Platform_ReadData(iFileHandle, pvDest, iNumBytes))
        {
            g_auFilePosition[iFileHandle] += iNumBytes;
            return true;
        }
        return false;
    }

    if (iNumBytes == 0)
    {
        return false;
    }

    if (g_axDecompressors[iFileHandle].IsActive())
    {
        int iNumBytesDecompressed = g_axDecompressors[iFileHandle].Decompress(pvDest, iNumBytes);
        g_auFilePosition[iFileHandle] += iNumBytesDecompressed;
        return iNumBytesDecompressed == iNumBytes;
    }

    if (Platform_ReadData(iFileHandle, pvDest, iNumBytes))
    {
        g_auFilePosition[iFileHandle] += iNumBytes;
        return true;
    }
    return false;
}

bool Asura_FileAccess::SkipData(int iFileHandle, int iNumBytes)
{
    if (s_abFileIsRaw[iFileHandle])
    {
        if (Platform_SkipUncompressedData(iFileHandle, iNumBytes))
        {
            g_auFilePosition[iFileHandle] += iNumBytes;
            return true;
        }
        return false;
    }

    if (g_axDecompressors[iFileHandle].m_iType != 0)
    {
        char dummyBuffer[1024];
        for (int i = 0; i < iNumBytes; i += 1024)
        {
            int bytesLeft = iNumBytes - i;
            if (!ReadData(iFileHandle, dummyBuffer, bytesLeft < 1024 ? bytesLeft : 1024, false))
            {
                return false;
            }
        }
    }
    else
    {
        if (!Platform_SkipUncompressedData(iFileHandle, iNumBytes))
        {
            return false;
        }
        g_auFilePosition[iFileHandle] += iNumBytes;
    }
    return true;
}

static char g_szReadStringBuffer[512];
static unsigned int g_uReadStringLength;

const char *Asura_FileAccess::ReadString(int iFileHandle, unsigned int *puLength, unsigned int *puSizeInInts)
{
    char *pcDest = g_szReadStringBuffer;

    bool bEndFound = false;
    g_uReadStringLength = 0;

    do
    {
        ReadData(iFileHandle, pcDest, 4, false);
        for (unsigned int u = 0; u < 4; u++)
        {
            if (*pcDest++ == 0)
            {
                bEndFound = true;
                break;
            }
            g_uReadStringLength++;
        }
    } while (!bEndFound && g_uReadStringLength < 512);

    if (g_uReadStringLength >= 512)
    {
        g_uReadStringLength = 512;
        g_szReadStringBuffer[511] = 0;
    }

    if (puLength)
    {
        *puLength = g_uReadStringLength;
    }
    if (puSizeInInts)
    {
        *puSizeInInts = (g_uReadStringLength + 4) / 4;
    }

    return *(unsigned int *)g_szReadStringBuffer == 0x00ffff00 ? 0 : g_szReadStringBuffer;
}

void Asura_FileAccess::Close(int iFileHandle, unsigned char *)
{
    if (s_abFileIsRaw[iFileHandle])
    {
        Platform_Close(iFileHandle);
        HandleList->ReleaseHandle(iFileHandle);
        return;
    }

    if (g_axDecompressors[iFileHandle].IsActive())
    {
        g_axDecompressors[iFileHandle].End();
    }

    Platform_Close(iFileHandle);
    HandleList->ReleaseHandle(iFileHandle);
}

const char *Asura_FileAccess::GetFilename(int iFileHandle)
{
    return g_aszFilenames[iFileHandle];
}

unsigned int Asura_FileAccess::GetFilePosition(int iFileHandle)
{
    return g_auFilePosition[iFileHandle];
}

bool Asura_FileAccess::ProcessAsuraFileHeader(int iFileHandle)
{
    char acHeader[8];

    if (ReadData(iFileHandle, acHeader, 8, false))
    {
        if (strnicmp(acHeader, "Asura   ", 5) != 0)
        {
            return false;
        }

        if (strnicmp(acHeader, "AsuraZlb", 8) == 0)
        {
            g_axDecompressors[iFileHandle].Begin(2, iFileHandle);
            g_axDecompressors[iFileHandle].Decompress(acHeader, 8);
            return true;
        }

        if (strnicmp(acHeader, "AsuraCmp", 8) == 0)
        {
            g_axDecompressors[iFileHandle].Begin(1, iFileHandle);
            g_axDecompressors[iFileHandle].Decompress(acHeader, 8);
            return true;
        }

        return strnicmp(acHeader, "Asura   ", 8) == 0;
    }
    return false;
}
