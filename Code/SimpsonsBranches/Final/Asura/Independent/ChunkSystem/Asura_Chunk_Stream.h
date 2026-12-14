#ifndef ASURA_CHUNK_STREAM_H
#define ASURA_CHUNK_STREAM_H

// Chunk streams: read / write chunked data (headers, padding, typed values) to a file, save block, memory block or
// chunk buffer.
#include "Asura_StreamValueViews.h"
#include "Asura_ProtoSaveBlock.h"
#include "Asura_StringView.h"

//-----------------------------------------------------------------------------
// Purpose: Chunk stream base.
//-----------------------------------------------------------------------------
// Tracks the chunk being read or written. Typed read / write operators sit on the derived stream's raw Read / Write
// / Skip.
class Asura_Chunk_Stream {
public:
    Asura_Chunk_Stream()
        : m_eState(STREAM_READY), m_iChunkID(0), m_iExpectedEndPosition(-1),
          m_uChunkStartPosition(0), m_iChunkSize(0), m_uResourceFileSizeOffset(0) {}
    virtual ~Asura_Chunk_Stream() {}
    virtual unsigned int Read(unsigned int size, void *destination) = 0;
    virtual unsigned int Skip(unsigned int size) = 0;
    virtual unsigned int Write(unsigned int size, const void *source) = 0;
    virtual unsigned int Write(unsigned int size, const void *source, unsigned int offset) = 0;
    virtual unsigned int GetPosition() const = 0;

    static unsigned char s_ucPaddingValue;

    bool ReadChunk_GetNextID(char *pcChunkBuffer);
    bool ReadChunk_GetNextHeader(char *pcChunkBuffer, int iHeaderSize);
    bool ReadChunk_End(bool bFinishedReading);
    void WriteChunk_Start(int iChunkID, int iVersion, int iFlags);
    void WriteChunk_End();
    void WritePadding(unsigned int size, unsigned char value);
    void SkipPadding(unsigned int size);
    Asura_Chunk_Stream &operator>>(int &value);
#define STREAM_VALUE_OPERATORS(Type) \
    Asura_Chunk_Stream &operator>>(Type &value); \
    Asura_Chunk_Stream &operator<<(Type value);
    Asura_Chunk_Stream &operator<<(int iValue);
    STREAM_VALUE_OPERATORS(unsigned int)
    STREAM_VALUE_OPERATORS(float)
    STREAM_VALUE_OPERATORS(short)
    STREAM_VALUE_OPERATORS(unsigned short)
    STREAM_VALUE_OPERATORS(char)
    STREAM_VALUE_OPERATORS(unsigned char)
    STREAM_VALUE_OPERATORS(bool)
    STREAM_VALUE_OPERATORS(wchar_t)
#undef STREAM_VALUE_OPERATORS
    Asura_Chunk_Stream &operator>>(Asura_RGBA &xValue);
    Asura_Chunk_Stream &operator>>(Asura_Quat &xValue);
    Asura_Chunk_Stream &operator<<(const Asura_Quat &value);
    Asura_Chunk_Stream &operator>>(Asura_Euler_3 &xValue);
    Asura_Chunk_Stream &operator<<(const Asura_Euler_3 &value);
    Asura_Chunk_Stream &operator>>(Asura_Vector_2 &xValue);
    Asura_Chunk_Stream &operator>>(Asura_Vector_3 &xValue);
    Asura_Chunk_Stream &operator<<(const Asura_Vector_3 &value);
    Asura_Chunk_Stream &operator>>(Asura_Matrix_3x3 &value);
    Asura_Chunk_Stream &operator<<(const Asura_Matrix_3x3 &value);
    Asura_Chunk_Stream &operator>>(Asura_Bounding_Box &value);
    Asura_Chunk_Stream &operator<<(const Asura_Bounding_Box &value);
    Asura_Chunk_Stream &operator<<(const Asura_Comp_Quat_Fast &value);
    void ReadString(char *szReadStringBuffer, unsigned int uBufferSize);
    void ReadString(Asura_String *pxString);
    Asura_Chunk_Stream &operator<<(const Asura_String &xString);
    // Current chunk's size; readers and writers pad each chunk to four bytes from it.
    int GetChunkSize() const { return m_iChunkSize; }
    // True once the current chunk's header has been read.
    bool HasReadChunkHeader() const { return m_eState == STREAM_READ_HEADER; }

protected:
    enum STREAM_STATE { STREAM_ERROR = -1, STREAM_READY, STREAM_READ_END,
                        STREAM_READ_ID, STREAM_READ_HEADER, STREAM_WRITING_CHUNK };
    STREAM_STATE m_eState;                         // 0x04
    union { int m_iChunkID; char m_acTextID[4]; }; // 0x08
    int m_iExpectedEndPosition;                    // 0x0C
    unsigned int m_uChunkStartPosition;            // 0x10
    int m_iChunkSize;                              // 0x14
    unsigned int m_uResourceFileSizeOffset;        // 0x18
};

typedef char StreamBaseSizeCheck[sizeof(Asura_Chunk_Stream) == 28 ? 1 : -1];
extern "C" void free(void *memory);

// Chunk stream over an open file.
class Asura_Chunk_File_Stream : public Asura_Chunk_Stream {
public:
    explicit Asura_Chunk_File_Stream(int fileHandle) : m_iFileHandle(fileHandle) {}
    // Handle of the file being read.
    int GetFileHandle() const { return m_iFileHandle; }
    virtual ~Asura_Chunk_File_Stream() {}
    virtual unsigned int Read(unsigned int size, void *destination);
    virtual unsigned int Skip(unsigned int uNumberOfBytes);
    virtual unsigned int Write(unsigned int size, const void *source);
    virtual unsigned int Write(unsigned int size, const void *source, unsigned int offset);
    virtual unsigned int GetPosition() const;
private:
    int m_iFileHandle; // 0x1C
};
typedef char FileStreamSizeCheck[sizeof(Asura_Chunk_File_Stream) == 32 ? 1 : -1];

// Chunk stream over a save block.
class Asura_Chunk_SaveBlock_Stream : public Asura_Chunk_Stream {
public:
    explicit Asura_Chunk_SaveBlock_Stream(Asura_ProtoSaveBlock *saveBlock)
        : m_pxSaveBlock(saveBlock) {}
    virtual ~Asura_Chunk_SaveBlock_Stream() {}
    virtual unsigned int Read(unsigned int size, void *destination);
    virtual unsigned int Skip(unsigned int size);
    virtual unsigned int Write(unsigned int size, const void *source);
    virtual unsigned int Write(unsigned int size, const void *source, unsigned int offset);
    virtual unsigned int GetPosition() const;
private:
    Asura_ProtoSaveBlock *m_pxSaveBlock; // 0x1C
};
typedef char SaveStreamSizeCheck[sizeof(Asura_Chunk_SaveBlock_Stream) == 32 ? 1 : -1];

// Chunk stream over a block of memory. Read-only over a const buffer; the dtor frees the block only when the stream
// owns it and may write to it.
class Asura_Chunk_Memory_Stream : public Asura_Chunk_Stream {
public:
    Asura_Chunk_Memory_Stream(unsigned char *pucBuffer, unsigned int uSize)
        : m_pucStartOfBlock(pucBuffer), m_uCurrentPosition(0), m_uSizeOfBlock(uSize), m_bReadOnly(false),
          m_bOwnsBuffer(false) {}
    Asura_Chunk_Memory_Stream(const unsigned char *pucBuffer, unsigned int uSize)
        : m_pucStartOfBlock((unsigned char *)pucBuffer), m_uCurrentPosition(0), m_uSizeOfBlock(uSize), m_bReadOnly(true),
          m_bOwnsBuffer(false) {}
    virtual ~Asura_Chunk_Memory_Stream()
    { if (m_bOwnsBuffer && !m_bReadOnly) free(m_pucStartOfBlock); }
    virtual unsigned int Read(unsigned int size, void *destination);
    virtual unsigned int Skip(unsigned int size);
    virtual unsigned int Write(unsigned int uNumberOfBytes, const void *pData);
    virtual unsigned int Write(unsigned int uNumberOfBytes, const void *pData, unsigned int uPosition);
    virtual unsigned int GetPosition() const;
    // Address of the current pos.
    void *GetAddress() const { return m_pucStartOfBlock + m_uCurrentPosition; }
private:
    unsigned char *m_pucStartOfBlock; // 0x1C
    unsigned int m_uCurrentPosition;  // 0x20
    unsigned int m_uSizeOfBlock;      // 0x24
    bool m_bReadOnly;                 // 0x28
    bool m_bOwnsBuffer;               // 0x29
};
typedef char MemoryStreamSizeCheck[sizeof(Asura_Chunk_Memory_Stream) == 44 ? 1 : -1];

// Chunk stream over a chunk buffer pointer, moved on as it reads or writes. Read-only over a const buffer.
class Asura_Chunk_ChunkBuffer_Stream : public Asura_Chunk_Stream {
public:
    explicit Asura_Chunk_ChunkBuffer_Stream(const char *&buffer)
        : m_pcStartOfBlock(const_cast<char *>(buffer)),
          m_pcMovingStartOfBlock(const_cast<char **>(&buffer)),
          m_uCurrentPosition(0), m_bReadOnly(true) {}
    explicit Asura_Chunk_ChunkBuffer_Stream(char *&buffer)
        : m_pcStartOfBlock(buffer), m_pcMovingStartOfBlock(&buffer), m_uCurrentPosition(0), m_bReadOnly(false) {}
    virtual ~Asura_Chunk_ChunkBuffer_Stream() {}
    virtual unsigned int Read(unsigned int size, void *destination);
    virtual unsigned int Skip(unsigned int size);
    virtual unsigned int Write(unsigned int size, const void *source);
    virtual unsigned int Write(unsigned int size, const void *source, unsigned int offset);
    virtual unsigned int GetPosition() const { return m_uCurrentPosition; }
private:
    char *m_pcStartOfBlock;          // 0x1C
    char **m_pcMovingStartOfBlock;   // 0x20
    unsigned int m_uCurrentPosition; // 0x24
    bool m_bReadOnly;                // 0x28
};
typedef char ChunkBufferStreamSizeCheck[sizeof(Asura_Chunk_ChunkBuffer_Stream) == 44 ? 1 : -1];

#endif
