#ifndef ASURA_HUFFMAN_H
#define ASURA_HUFFMAN_H

// Huffman stream header: compressed / uncompressed sizes, number of codes of each length, the byte each code
// stands for.
class Asura_Huffman_Package {
public:
    unsigned int m_uCompressedDataSize;         // 0x0
    unsigned int m_uUncompressedDataSize;       // 0x4
    int m_aiCodelengthCount[11];                // 0x8
    unsigned char m_aucByteAssignment[256];     // 0x34
};
typedef char AsuraHuffmanPackageSize[sizeof(Asura_Huffman_Package) == 308 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Huffman stream decoder.
//-----------------------------------------------------------------------------
// Reads 32-bit words from memory, or from a file when there's no source data. Decompress may stop when its output
// is full and resume later inside its decode loop.
class Asura_Huffman_Decoder {
public:
    Asura_Huffman_Decoder();
    ~Asura_Huffman_Decoder();
    void Begin(int iFileHandle);
    void End();
    unsigned int Decompress(void *pvDest, unsigned int uNumBytes);

private:
    unsigned int *m_puSrcData;                  // 0x0 the source in memory, or null to read the file
    int m_iFileHandle;                          // 0x4
    Asura_Huffman_Package m_xPackage;           // 0x8 the stream header read by Begin
    int *m_piTable;                             // 0x13C the 2048-entry decode table (a code width and its byte each)
    int m_iAvailable;                           // 0x140
    int m_iReserve;                             // 0x144
    int m_iWid;                                 // 0x148
    unsigned int m_uBits;                       // 0x14C
    unsigned int m_uResBits;                    // 0x150
    int m_iFill;                                // 0x154
    unsigned int m_uBytesRead;                  // 0x158
    bool m_bJumpIntoLoop;                       // 0x15C resume inside the decode loop
};
typedef char AsuraHuffmanDecoderSize[sizeof(Asura_Huffman_Decoder) == 352 ? 1 : -1];

#endif
