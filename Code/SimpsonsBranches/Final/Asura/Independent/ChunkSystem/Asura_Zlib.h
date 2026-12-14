#ifndef ASURA_ZLIB_H
#define ASURA_ZLIB_H

// zlib stream decoder; inflates compressed data from memory or a file.
#include "zlib.h"

// 12-byte stream header read from the file by Begin.
class Asura_Zlib_Header {
public:
    unsigned int m_uBigEndian;                  // 0x00
    unsigned int m_uCompressedSize;             // 0x04
    unsigned int m_uUncompressedSize;           // 0x08
};
typedef char AsuraZlibHeaderSize[sizeof(Asura_Zlib_Header) == 12 ? 1 : -1];

// Inflates a zlib stream through a 64-byte input buffer and a 128-byte output buffer.
class Asura_Zlib_Decoder {
public:
    Asura_Zlib_Decoder();
    ~Asura_Zlib_Decoder();
    void Begin(int iFileHandle);
private:
    void SetupCommonState();
public:
    void End();
    unsigned int Decompress(void *pDest, unsigned int uNumBytes);

private:
    unsigned char *m_pucSource;                 // 0x00 null when reading from a file
    int m_iFileHandle;                          // 0x04 -1 when reading from memory
    Asura_Zlib_Header m_xHeader;                // 0x08
    unsigned char *m_pucInputBuffer;            // 0x14
    unsigned char *m_pucOutputBuffer;           // 0x18
    unsigned int m_uRemainingSource;            // 0x1C compressed bytes still to read
    unsigned char *m_pucOutputBufferReadPos;    // 0x20
    unsigned int m_uOutputBufferBytesLeft;      // 0x24
    bool m_bStreamOpen;                         // 0x28
    z_stream m_xZlibStream;                     // 0x2C
};
typedef char AsuraZlibDecoderSize[sizeof(Asura_Zlib_Decoder) == 100 ? 1 : -1];

#endif
