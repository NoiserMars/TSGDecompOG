// Huffman decoder for compressed resource files. Decode table is indexed by eleven bits of the bit buffer; a code of
// length n fills every 2^n-th entry from its bit-reversed position.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_FileAccess.h"
#include "Asura_Huffman.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static void Decode_MakeDecodeTable(const int *piCodelengthCount, const unsigned char *pucByteAssignment, int *piTable);

Asura_Huffman_Decoder::Asura_Huffman_Decoder()
{
    m_piTable = new int[2048];
}

Asura_Huffman_Decoder::~Asura_Huffman_Decoder()
{
    delete[] m_piTable;
}

// Starts decoding a file: reads code lengths and byte assignments, builds the decode table.
void Asura_Huffman_Decoder::Begin(int iFileHandle)
{
    m_iFileHandle = iFileHandle;
    m_puSrcData = 0;
    Asura_FileAccess::Platform_ReadData(iFileHandle, &m_xPackage, sizeof(Asura_Huffman_Package));
    Decode_MakeDecodeTable(m_xPackage.m_aiCodelengthCount, m_xPackage.m_aucByteAssignment, m_piTable);
    m_iAvailable = 0;
    m_iReserve = 0;
    m_iWid = 0;
    m_uBits = 0;
    m_uResBits = 0;
    m_iFill = 0;
    m_uBytesRead = 0;
    m_bJumpIntoLoop = false;
}

void Asura_Huffman_Decoder::End()
{
}

// Decodes uNumBytes into pvDest.
unsigned int Asura_Huffman_Decoder::Decompress(void *pvDest, unsigned int uNumBytes)
{
    unsigned char *pucDest = (unsigned char *)pvDest;
    unsigned char *pucDestStart = pucDest;
    short *psTableStart = (short *)m_piTable;
    unsigned char *p;

    if (m_bJumpIntoLoop)
        goto JumpIntoLoop;
    m_bJumpIntoLoop = true;
    do {
        m_iAvailable += m_iWid;
        m_iFill = 31 - m_iAvailable;
        m_uBits <<= m_iFill;
        if (m_iFill > m_iReserve) {
            m_iFill -= m_iReserve;
            m_iAvailable += m_iReserve;
            if (m_iReserve)
                m_uBits = (m_uBits >> m_iReserve) | (m_uResBits << (32 - m_iReserve));
            if (m_uBytesRead < m_xPackage.m_uCompressedDataSize) {
                if (m_puSrcData)
                    m_uResBits = *m_puSrcData++;
                else
                    Asura_FileAccess::Platform_ReadData(m_iFileHandle, &m_uResBits, 4);
            } else {
                m_uResBits = 0;
            }
            m_iReserve = 32;
            m_uBytesRead += 4;
        }
        m_uBits = (m_uBits >> m_iFill) | (m_uResBits << (32 - m_iFill));
        m_uResBits >>= m_iFill;
        m_iReserve -= m_iFill;
        m_iAvailable = 31;
        goto JumpIntoLoop;
        do {
            m_uBits >>= m_iWid;
            *pucDest++ = p[1];
            {
                unsigned int uBytesDecoded = pucDest - pucDestStart;
                if (uBytesDecoded == uNumBytes)
                    return uBytesDecoded;
            }
JumpIntoLoop:
            p = (unsigned char *)(psTableStart + (m_uBits & 0xffe));
            m_iWid = p[0];
            m_iAvailable -= m_iWid;
        } while (m_iAvailable >= 0);
    } while (m_iAvailable > -32);
    return pucDest - pucDestStart;
}

// Builds the decode table from the code count per length and the bytes they stand for.
static void Decode_MakeDecodeTable(const int *piCodelengthCount, const unsigned char *pucByteAssignment, int *piTable)
{
    int thisdepth, depthbit, repcount, repspace, lenbits, temp, count;
    int *outp;
    int o;
    unsigned char *p;

    p = (unsigned char *)pucByteAssignment + 255;
    outp = piTable;
    o = 0;
    thisdepth = 0;
    repcount = 2048;
    depthbit = 1;
    repspace = 4;
    for (;;) {
        thisdepth++;
        depthbit <<= 1;
        repspace <<= 1;
        repcount >>= 1;
        count = *piCodelengthCount++;
        if (!count)
            continue;
        do {
            if (p < pucByteAssignment)
                lenbits = 255;
            else
                lenbits = thisdepth | (*p-- << 8);
            {
                unsigned char *pucOutput = (unsigned char *)(outp + (o >> 2));
                temp = repcount;
                do {
                    pucOutput[0] = lenbits & 0xff;
                    pucOutput[1] = (lenbits >> 8) & 0xff;
                    pucOutput[2] = (lenbits >> 16) & 0xff;
                    pucOutput[3] = (lenbits >> 24) & 0xff;
                    pucOutput += depthbit * sizeof(int);
                } while (--temp);
            }
            temp = repspace;
            do {
                temp >>= 1;
                if (temp & 3)
                    return;
                o ^= temp;
            } while (!(o & temp));
        } while (--count);
    }
}
