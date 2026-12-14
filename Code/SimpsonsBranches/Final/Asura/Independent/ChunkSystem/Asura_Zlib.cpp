// zlib decoder. Inflates a zlib stream read from a file in 64-byte blocks through a 128-byte output buffer, or
// straight into the caller's buffer when more than 128 bytes are wanted. Once the compressed bytes run out, the
// rest of the request is read from the file as is.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_FileAccess.h"
#include "Asura_Zlib.h"

extern "C" void *memcpy(void *destination, const void *source, unsigned long size);

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Allocation callbacks handed to zlib. Never set, so zlib uses its own.
static alloc_func g_pfnAllocCB;
static free_func g_pfnFreeCB;

Asura_Zlib_Decoder::Asura_Zlib_Decoder()
{
    m_pucSource = 0;
    m_iFileHandle = -1;
    m_bStreamOpen = false;
    m_pucInputBuffer = new unsigned char[64];
    m_pucOutputBuffer = new unsigned char[128];
}

Asura_Zlib_Decoder::~Asura_Zlib_Decoder()
{
    delete[] m_pucInputBuffer;
    delete[] m_pucOutputBuffer;
}

// Starts decoding from a file: reads the header, opens the stream.
void Asura_Zlib_Decoder::Begin(int iFileHandle)
{
    m_iFileHandle = iFileHandle;
    m_pucSource = 0;
    Asura_FileAccess::Platform_ReadData(iFileHandle, &m_xHeader, sizeof(Asura_Zlib_Header));
    SetupCommonState();
}

// Opens the zlib stream (2^13 window) over a memory source or the file.
void Asura_Zlib_Decoder::SetupCommonState()
{
    m_pucOutputBufferReadPos = m_pucOutputBuffer;
    m_uOutputBufferBytesLeft = 0;
    m_xZlibStream.zalloc = g_pfnAllocCB;
    m_xZlibStream.zfree = g_pfnFreeCB;
    m_xZlibStream.opaque = 0;
    if (m_pucSource) {
        m_xZlibStream.avail_in = m_xHeader.m_uCompressedSize;
        m_xZlibStream.next_in = m_pucSource;
        m_uRemainingSource = 0;
    } else {
        m_xZlibStream.avail_in = 0;
        m_xZlibStream.next_in = 0;
        m_uRemainingSource = m_xHeader.m_uCompressedSize;
    }
    if (inflateInit2(&m_xZlibStream, 13) == Z_OK)
        m_bStreamOpen = true;
    else
        m_bStreamOpen = false;
}

void Asura_Zlib_Decoder::End()
{
    if (m_bStreamOpen) {
        inflateEnd(&m_xZlibStream);
        m_bStreamOpen = false;
    }
}

// Decodes up to uNumBytes into pDest; returns how many were produced.
unsigned int Asura_Zlib_Decoder::Decompress(void *pDest, unsigned int uNumBytes)
{
    if (!uNumBytes)
        return 0;
    if (!m_bStreamOpen)
        return 0;
    unsigned char *pucDestStart = (unsigned char *)pDest;
    unsigned int uBytesLeft = uNumBytes;
    bool bDirect = false;
    for (;;) {
        if (!bDirect) {
            if (m_uOutputBufferBytesLeft) {
                unsigned int uCopy = m_uOutputBufferBytesLeft < uBytesLeft ? m_uOutputBufferBytesLeft : uBytesLeft;
                memcpy(pDest, m_pucOutputBufferReadPos, uCopy);
                uBytesLeft -= uCopy;
                pDest = (unsigned char *)pDest + uCopy;
                m_uOutputBufferBytesLeft -= uCopy;
                m_pucOutputBufferReadPos += uCopy;
                if (!uBytesLeft)
                    return uNumBytes;
            }
            if (uBytesLeft > 128) {
                m_xZlibStream.avail_out = uBytesLeft;
                bDirect = true;
                m_xZlibStream.next_out = (Bytef *)pDest;
            } else {
                m_xZlibStream.avail_out = 128;
                m_xZlibStream.next_out = m_pucOutputBuffer;
            }
        } else {
            uBytesLeft = m_xZlibStream.avail_out;
        }
        if (!m_xZlibStream.avail_in) {
            unsigned int uRead = m_uRemainingSource < 64 ? m_uRemainingSource : 64;
            if (!uRead) {
                if (m_iFileHandle != -1 &&
                    Asura_FileAccess::Platform_ReadData(m_iFileHandle, pucDestStart + (uNumBytes - uBytesLeft),
                                                        uBytesLeft))
                    return uNumBytes;
                return uNumBytes - uBytesLeft;
            }
            if (!Asura_FileAccess::Platform_ReadData(m_iFileHandle, m_pucInputBuffer, uRead))
                return uNumBytes - uBytesLeft;
            m_uRemainingSource -= uRead;
            m_xZlibStream.avail_in = uRead;
            m_xZlibStream.next_in = m_pucInputBuffer;
        }
        int iResult = inflate(&m_xZlibStream, Z_NO_FLUSH);
        if (iResult != Z_OK && iResult != Z_STREAM_END)
            return uNumBytes - uBytesLeft;
        if (bDirect) {
            if (!m_xZlibStream.avail_out)
                return uNumBytes;
        } else {
            m_pucOutputBufferReadPos = m_pucOutputBuffer;
            m_uOutputBufferBytesLeft = 128 - m_xZlibStream.avail_out;
        }
    }
}
