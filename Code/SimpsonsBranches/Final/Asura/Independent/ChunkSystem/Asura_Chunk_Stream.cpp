// Chunk streams. Read / write chunked data (ID, size, version and flags header, then the body) through files, save
// blocks, growable memory blocks and chunk buffers; typed read and write operators.
// NOTE: the original is compiled with file-level inlining, so later functions can be inlined into earlier ones.

#include "Asura_Chunk_Stream.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_FileAccess.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
unsigned char Asura_Chunk_Stream::s_ucPaddingValue = 0;

extern "C" void free(void *memory);
extern "C" void *malloc(unsigned long size);
extern "C" void *memcpy(void *destination, const void *source, unsigned long size);
#include "Asura_Platform_MemoryManagement.h"

// Reads the next chunk ID; an ID of 0 marks the end of the chunks.
bool Asura_Chunk_Stream::ReadChunk_GetNextID(char *pcChunkBuffer)
{
    if (m_eState == STREAM_ERROR) return false;
    Read(4, pcChunkBuffer);
    m_iChunkID = *reinterpret_cast<int *>(pcChunkBuffer);
    m_eState = m_iChunkID ? STREAM_READ_ID : STREAM_READ_END;
    return m_iChunkID != 0;
}

// Reads the rest of the chunk header and works out where the chunk ends.
bool Asura_Chunk_Stream::ReadChunk_GetNextHeader(char *pcChunkBuffer, int iHeaderSize)
{
    if (m_eState == STREAM_ERROR) return false;
    int bytesRead = Read(iHeaderSize - 4, pcChunkBuffer + 4);
    int chunkSize = *reinterpret_cast<int *>(pcChunkBuffer + 4);
    m_iExpectedEndPosition = chunkSize + GetPosition() - iHeaderSize;
    m_eState = STREAM_READ_HEADER;
    return bytesRead == iHeaderSize - 4;
}

// Skips any unread part of the chunk; fails if more than the chunk was read.
bool Asura_Chunk_Stream::ReadChunk_End(bool bFinishedReading)
{
    if (m_eState == STREAM_ERROR) return false;
    int iPositionDifference = m_iExpectedEndPosition - GetPosition();
    if (iPositionDifference != 0) {
        if (iPositionDifference < 0) {
            m_eState = STREAM_ERROR;
            return false;
        }
        Skip(iPositionDifference);
    }
    m_eState = STREAM_READY;
    return true;
}

// Starts a chunk; the size is written as 0 and filled in by WriteChunk_End.
void Asura_Chunk_Stream::WriteChunk_Start(int iChunkID, int iVersion, int iFlags)
{
    m_iChunkSize = 0;
    m_uChunkStartPosition = GetPosition();
    m_eState = STREAM_WRITING_CHUNK;
    *this << iChunkID << m_iChunkSize << iVersion << iFlags;
}

// Writes the chunk's final size back into its header.
void Asura_Chunk_Stream::WriteChunk_End()
{
    int iChunkSizeToWrite = m_iChunkSize;
    Write(4, &iChunkSizeToWrite, m_uChunkStartPosition + 4);
    m_eState = STREAM_READY;
}

void Asura_Chunk_Stream::WritePadding(unsigned int size, unsigned char value)
{
    unsigned int u = 0;
    if (size != 0) {
        unsigned char byte = value;
        while (u < size) {
            Write(1, &byte);
            ++u;
        }
    }
}

void Asura_Chunk_Stream::SkipPadding(unsigned int size)
{
    if (size != 0) Skip(size);
}

Asura_Chunk_Stream &Asura_Chunk_Stream::operator>>(int &value)
{
    Read(4, &value);
    return *this;
}

// The plain read and write operators copy the value's bytes.
#define STREAM_READ(Type) \
    Asura_Chunk_Stream &Asura_Chunk_Stream::operator>>(Type &value) \
    { Read(sizeof(Type), &value); return *this; }
#define STREAM_WRITE(Type) \
    Asura_Chunk_Stream &Asura_Chunk_Stream::operator<<(Type value) \
    { Write(sizeof(Type), &value); return *this; }
STREAM_WRITE(int)
STREAM_READ(unsigned int)
STREAM_WRITE(unsigned int)
STREAM_READ(float)
STREAM_WRITE(float)
STREAM_READ(short)
STREAM_WRITE(short)
STREAM_READ(unsigned short)
STREAM_WRITE(unsigned short)
STREAM_READ(char)
STREAM_WRITE(char)
STREAM_READ(unsigned char)
STREAM_WRITE(unsigned char)
// A bool is read as a byte.
Asura_Chunk_Stream &Asura_Chunk_Stream::operator>>(bool &value)
{
    unsigned char byte;
    Read(1, &byte);
    value = byte != 0;
    return *this;
}
STREAM_WRITE(bool)
STREAM_READ(wchar_t)
STREAM_WRITE(wchar_t)
#undef STREAM_READ
#undef STREAM_WRITE

Asura_Chunk_Stream &Asura_Chunk_Stream::operator<<(const Asura_Comp_Quat_Fast &value)
{ return *this << value.uBits; }

Asura_Chunk_Stream &Asura_Chunk_Stream::operator>>(Asura_RGBA &value)
{ return *this >> value.m_fR >> value.m_fG >> value.m_fB >> value.m_fA; }

Asura_Chunk_Stream &Asura_Chunk_Stream::operator>>(Asura_Quat &value)
{ return *this >> value.x >> value.y >> value.z >> value.w; }

Asura_Chunk_Stream &Asura_Chunk_Stream::operator<<(const Asura_Quat &value)
{ return *this << value.x << value.y << value.z << value.w; }

Asura_Chunk_Stream &Asura_Chunk_Stream::operator>>(Asura_Euler_3 &value)
{ return *this >> value.x >> value.y >> value.z; }

Asura_Chunk_Stream &Asura_Chunk_Stream::operator<<(const Asura_Euler_3 &value)
{ return *this << value.x << value.y << value.z; }

// Reads a zero-terminated string stored in four-byte words into a buffer.
void Asura_Chunk_Stream::ReadString(char *szReadStringBuffer, unsigned int uBufferSize)
{
    // NOTE: caller must supply at least four writable bytes. A string longer than the buffer is cut short, but the rest
    // is still read up to its terminating word.
    char *pcDest = szReadStringBuffer;
    uBufferSize &= ~3U;
    bool bEndFound = false;
    unsigned int length = 0;
    do {
        Read(4, pcDest);
        for (unsigned int i = 0; i < 4; ++i) {
            if (*pcDest++ == 0) { bEndFound = true; break; }
            ++length;
        }
    } while (!bEndFound && length < uBufferSize);
    if (length >= uBufferSize) {
        szReadStringBuffer[uBufferSize - 1] = 0;
        char tail[4];
        pcDest = tail;
        for (;;) {
            Read(4, pcDest);
            for (unsigned int i = 0; i < 4; ++i)
                if (tail[i] == 0) return;
        }
    }
}

// Reads a string; the marker word 0x00FFFF00 stands for an empty (unallocated) string.
void Asura_Chunk_Stream::ReadString(Asura_String *pxString)
{
    char buffer[512] = {0};
    ReadString(buffer, sizeof(buffer));
    if (pxString) {
        if (*reinterpret_cast<unsigned int *>(buffer) == 0x00ffff00)
            pxString->Clear();
        else *pxString = buffer;
    }
}

// Writes a string padded to whole words, or the marker word for an unallocated string.
Asura_Chunk_Stream &Asura_Chunk_Stream::operator<<(const Asura_String &value)
{
    if (value.Buffer) {
        int zero = 0;
        Write(value.MemoryAllocatedInBytes, value.Buffer);
        int padding = (value.MemoryAllocatedInBytes == 0 ?
                       1 : (value.MemoryAllocatedInBytes + 3) / 4) * 4 - value.MemoryAllocatedInBytes;
        if (padding) Write(padding, &zero);
    } else {
        int marker = 0x00ffff00;
        Write(4, &marker);
        return *this;
    }
    return *this;
}

Asura_Chunk_Stream &Asura_Chunk_Stream::operator>>(Asura_Vector_2 &value)
{ return *this >> value.x >> value.y; }

Asura_Chunk_Stream &Asura_Chunk_Stream::operator>>(Asura_Vector_3 &value)
{ return *this >> value.x >> value.y >> value.z; }

Asura_Chunk_Stream &Asura_Chunk_Stream::operator<<(const Asura_Vector_3 &value)
{ return *this << value.x << value.y << value.z; }

Asura_Chunk_Stream &Asura_Chunk_Stream::operator>>(Asura_Matrix_3x3 &value)
{
    unsigned int i = 0;
    float *cursor = &value.Element[0][0];
    for (; i < 9; ++i, ++cursor) *this >> *cursor;
    return *this;
}

Asura_Chunk_Stream &Asura_Chunk_Stream::operator<<(const Asura_Matrix_3x3 &value)
{
    unsigned int i = 0;
    const float *cursor = &value.Element[0][0];
    for (; i < 9; ++i, ++cursor) *this << *cursor;
    return *this;
}

Asura_Chunk_Stream &Asura_Chunk_Stream::operator>>(Asura_Bounding_Box &value)
{
    unsigned int i = 0;
    float *cursor = value.m_fElement;
    for (; i < 6; ++i, ++cursor) *this >> *cursor;
    return *this;
}

Asura_Chunk_Stream &Asura_Chunk_Stream::operator<<(const Asura_Bounding_Box &value)
{
    unsigned int i = 0;
    const float *cursor = value.m_fElement;
    for (; i < 6; ++i, ++cursor) *this << *cursor;
    return *this;
}

unsigned int Asura_Chunk_File_Stream::Read(unsigned int size, void *destination)
{
    if (Asura_FileAccess::ReadData(m_iFileHandle, destination, size, false)) {
        m_iChunkSize += size;
        return size;
    }
    return 0;
}

unsigned int Asura_Chunk_File_Stream::Skip(unsigned int uNumberOfBytes)
{
    if (Asura_FileAccess::SkipData(m_iFileHandle, uNumberOfBytes)) {
        m_iChunkSize += uNumberOfBytes;
        return uNumberOfBytes;
    }
    return 0;
}

// A file stream cannot be written to.
unsigned int Asura_Chunk_File_Stream::Write(unsigned int, const void *) { return 0; }

unsigned int Asura_Chunk_File_Stream::Write(unsigned int, const void *, unsigned int) { return 0; }

unsigned int Asura_Chunk_File_Stream::GetPosition() const
{ return Asura_FileAccess::GetFilePosition(m_iFileHandle); }

// A save-block stream can only be written to.
unsigned int Asura_Chunk_SaveBlock_Stream::Read(unsigned int, void *) { return 0; }

unsigned int Asura_Chunk_SaveBlock_Stream::Skip(unsigned int) { return 0; }

unsigned int Asura_Chunk_SaveBlock_Stream::Write(unsigned int size, const void *source)
{
    if (m_pxSaveBlock) {
        m_pxSaveBlock->AddData(source, size);
        m_iChunkSize += size;
        return size;
    }
    return 0;
}

unsigned int Asura_Chunk_SaveBlock_Stream::Write(unsigned int size, const void *source, unsigned int offset)
{
    if (m_pxSaveBlock) {
        memcpy(m_pxSaveBlock->m_pcStart + offset, source, size);
        return size;
    }
    return 0;
}

unsigned int Asura_Chunk_SaveBlock_Stream::GetPosition() const
{
    return m_pxSaveBlock->m_pcCurrentPos - m_pxSaveBlock->m_pcStart;
}

// Memory stream: reads and writes a block of memory; can grow a block it owns.
unsigned int Asura_Chunk_Memory_Stream::Read(unsigned int size, void *destination)
{
    unsigned char *pucStart = m_pucStartOfBlock + m_uCurrentPosition;
    if (size + m_uCurrentPosition > m_uSizeOfBlock) return 0;
    memcpy(destination, pucStart, size);
    m_uCurrentPosition += size;
    m_iChunkSize += size;
    return size;
}

unsigned int Asura_Chunk_Memory_Stream::Skip(unsigned int size)
{
    if (size + m_uCurrentPosition > m_uSizeOfBlock) return 0;
    m_uCurrentPosition += size;
    m_iChunkSize += size;
    return size;
}

unsigned int Asura_Chunk_Memory_Stream::Write(unsigned int uNumberOfBytes, const void *pData)
{
    // NOTE: a buffer the stream owns doubles in size until the data fits; a failed allocation leaves no buffer.
    if (m_bReadOnly) return 0;
    if (uNumberOfBytes + m_uCurrentPosition > m_uSizeOfBlock) {
        if (m_bOwnsBuffer) {
            unsigned int increase = m_uSizeOfBlock;
            while (increase <= uNumberOfBytes + m_uCurrentPosition - m_uSizeOfBlock) increase *= 2;
            unsigned int newSize = increase + m_uSizeOfBlock;
            unsigned char *replacement = static_cast<unsigned char *>(malloc(newSize));
            if (replacement) memcpy(replacement, m_pucStartOfBlock, m_uSizeOfBlock);
            free(m_pucStartOfBlock);
            m_pucStartOfBlock = replacement;
            m_uSizeOfBlock = newSize;
        } else return 0;
    }
    memcpy(m_pucStartOfBlock + m_uCurrentPosition, pData, uNumberOfBytes);
    m_uCurrentPosition += uNumberOfBytes;
    m_iChunkSize += uNumberOfBytes;
    return uNumberOfBytes;
}

unsigned int Asura_Chunk_Memory_Stream::Write(unsigned int uNumberOfBytes, const void *pData, unsigned int uPosition)
{
    if (m_bReadOnly) return 0;
    if (uNumberOfBytes + uPosition > m_uSizeOfBlock) {
        if (m_bOwnsBuffer) {
            unsigned int increase = m_uSizeOfBlock;
            while (increase <= uNumberOfBytes + uPosition - m_uSizeOfBlock) increase *= 2;
            unsigned int newSize = increase + m_uSizeOfBlock;
            unsigned char *replacement = static_cast<unsigned char *>(malloc(newSize));
            if (replacement) memcpy(replacement, m_pucStartOfBlock, m_uSizeOfBlock);
            free(m_pucStartOfBlock);
            m_pucStartOfBlock = replacement;
            m_uSizeOfBlock = newSize;
        } else return 0;
    }
    memcpy(m_pucStartOfBlock + uPosition, pData, uNumberOfBytes);
    return uNumberOfBytes;
}

unsigned int Asura_Chunk_Memory_Stream::GetPosition() const
{ return m_uCurrentPosition; }

// Chunk-buffer stream; reads and writes through a moving pointer into a chunk buffer.
unsigned int Asura_Chunk_ChunkBuffer_Stream::Read(unsigned int size, void *destination)
{
    memcpy(destination, *m_pcMovingStartOfBlock, size);
    *m_pcMovingStartOfBlock += size;
    m_uCurrentPosition += size;
    m_iChunkSize += size;
    return size;
}

unsigned int Asura_Chunk_ChunkBuffer_Stream::Skip(unsigned int size)
{
    *m_pcMovingStartOfBlock += size;
    m_uCurrentPosition += size;
    m_iChunkSize += size;
    return size;
}

unsigned int Asura_Chunk_ChunkBuffer_Stream::Write(unsigned int size, const void *source)
{
    if (m_bReadOnly) return 0;
    memcpy(*m_pcMovingStartOfBlock, source, size);
    *m_pcMovingStartOfBlock += size;
    m_uCurrentPosition += size;
    m_iChunkSize += size;
    return size;
}

unsigned int Asura_Chunk_ChunkBuffer_Stream::Write(unsigned int size, const void *source, unsigned int offset)
{
    if (m_bReadOnly) return 0;
    if (offset > m_uCurrentPosition) return 0;
    memcpy(m_pcStartOfBlock + offset, source, size);
    return size;
}
