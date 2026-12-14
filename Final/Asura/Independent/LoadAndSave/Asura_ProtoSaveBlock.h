#ifndef ASURA_PROTO_SAVE_BLOCK_H
#define ASURA_PROTO_SAVE_BLOCK_H

// Save block base. Buffer written from its start, tracks space used / left; derived blocks implement
// GetAccessPointer.
class Asura_ProtoSaveBlock {
public:
    virtual ~Asura_ProtoSaveBlock() {}
    virtual void *GetAccessPointer(int size) = 0;
    bool AddAsuraTerminator();
    bool AddData(const void *pvSrc, int iSize);
    void Clear(bool writeHeader);
    void Truncate(unsigned int size);
    char *m_pcStart;
    char *m_pcCurrentPos;
protected:
    unsigned int m_uSize;
public:
    unsigned int m_uSpaceLeft;
    unsigned int m_uSpaceUsed;
};
typedef char SaveBlockSizeCheck[sizeof(Asura_ProtoSaveBlock) == 24 ? 1 : -1];
// Save block over a fixed buffer of the given size.
class Asura_StaticSaveBlock : public Asura_ProtoSaveBlock {
public:
    explicit Asura_StaticSaveBlock(int iBufferSize);
    virtual ~Asura_StaticSaveBlock();
    virtual void *GetAccessPointer(int size);
};
typedef char StaticSaveBlockSizeCheck[sizeof(Asura_StaticSaveBlock) == 24 ? 1 : -1];
#endif
