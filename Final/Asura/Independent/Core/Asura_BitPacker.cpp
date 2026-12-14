// Bit packer / unpacker. Writes values of any bit width into a byte buffer, MSB first, and reads them back.
#include "Asura_BitPacker.h"
#include "Asura_MemoryManagement_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

extern "C" void *malloc(unsigned long size);
extern "C" void free(void *memory);
extern "C" void *memset(void *memory, int value, unsigned long size);

#include "Asura_Platform_MemoryManagement.h"

// Allocates a zeroed buffer of the given size.
Asura_BitPacker::Asura_BitPacker(unsigned int uBufferSizeInBytes)
{
    m_pucBuffer = static_cast<unsigned char *>(malloc(uBufferSizeInBytes));
    m_uBufferSize = uBufferSizeInBytes;
    memset(m_pucBuffer, 0, uBufferSizeInBytes);
    m_uNextBitToWrite = 0;
    m_uBytesSkipped = 0;
}

Asura_BitPacker::~Asura_BitPacker()
{
    free(m_pucBuffer);
}

// Appends the low num_bits_to_pack bits of value; fills the partly used byte first, then whole bytes.
void Asura_BitPacker::Pack(unsigned int value, unsigned int num_bits_to_pack)
{
    unsigned int nextBit = m_uNextBitToWrite;
    value <<= 32 - num_bits_to_pack;
    unsigned int empty_space_this_byte = (8 - (nextBit & 7)) & 7;
    m_uNextBitToWrite = nextBit + num_bits_to_pack;
    unsigned char *dest = m_pucBuffer + (nextBit >> 3);
    if (empty_space_this_byte != 0) {
        unsigned int to_copy = empty_space_this_byte;
        if (empty_space_this_byte > num_bits_to_pack) to_copy = num_bits_to_pack;
        *dest = (value >> (32 - empty_space_this_byte)) | *dest;
        value <<= to_copy;
        ++dest;
    }
    for (; value != 0; value <<= 8) {
        *dest++ = static_cast<unsigned char>(value >> 24);
    }
}

// The packed bytes and their count, rounding the last partial byte up.
void Asura_BitPacker::GetResult(const unsigned char **buffer, unsigned int *size) const
{
    *size = (m_uNextBitToWrite + 7) >> 3;
    *buffer = m_pucBuffer;
}

Asura_BitUnpacker::Asura_BitUnpacker(const unsigned char *buffer, unsigned int size)
{
    m_pucBuffer = buffer;
    m_uNumBitsRemaining = size << 3;
    m_uNextBitToRead = 0;
}

// Reads the next uNumBitsToUnpack bits; returns 0 and empties the unpacker if not enough remain.
unsigned int Asura_BitUnpacker::Unpack(unsigned int uNumBitsToUnpack)
{
    unsigned int result = 0;
    if (uNumBitsToUnpack > m_uNumBitsRemaining) {
        m_uNumBitsRemaining = 0;
        return 0;
    }
    m_uNumBitsRemaining -= uNumBitsToUnpack;
    for (unsigned int remaining = uNumBitsToUnpack; remaining != 0; --remaining) {
        unsigned int destMask = 1 << (uNumBitsToUnpack - 1);
        if (m_pucBuffer[m_uNextBitToRead >> 3] & (1 << (7 - (m_uNextBitToRead & 7)))) {
            result |= destMask;
        }
        --uNumBitsToUnpack;
        ++m_uNextBitToRead;
    }
    return result;
}
