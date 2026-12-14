#ifndef ASURA_BITPACKER_H
#define ASURA_BITPACKER_H

// Bit packing for network messages; each value is written and read back with an exact bit count.

// Packs values into a byte buffer, each with its own bit count.
class Asura_BitPacker {
public:
    explicit Asura_BitPacker(unsigned int uBufferSizeInBytes);
    ~Asura_BitPacker();
    void Pack(unsigned int value, unsigned int num_bits_to_pack);
    void GetResult(const unsigned char **buffer, unsigned int *size) const;

private:
    unsigned int m_uNextBitToWrite; // 0x00
    unsigned int m_uBytesSkipped;   // 0x04
    unsigned int m_uBufferSize;     // 0x08
    unsigned char *m_pucBuffer;     // 0x0C
};

// Reads values back out of a packed buffer, each with its own bit count.
class Asura_BitUnpacker {
public:
    Asura_BitUnpacker(const unsigned char *buffer, unsigned int size);
    unsigned int Unpack(unsigned int uNumBitsToUnpack);
    // Pos of the next bit to read, i.e. bits read so far.
    unsigned int GetNextBitToRead() const { return m_uNextBitToRead; }

private:
    unsigned int m_uNumBitsRemaining; // 0x00
    unsigned int m_uNextBitToRead;    // 0x04
    const unsigned char *m_pucBuffer; // 0x08
};

// Layout checks
typedef char BitPackerSizeCheck[sizeof(Asura_BitPacker) == 16 ? 1 : -1];
typedef char BitUnpackerSizeCheck[sizeof(Asura_BitUnpacker) == 12 ? 1 : -1];
#endif
