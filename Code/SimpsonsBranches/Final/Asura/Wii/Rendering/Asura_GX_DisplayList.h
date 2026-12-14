#ifndef ASURA_GX_DISPLAYLIST_H
#define ASURA_GX_DISPLAYLIST_H

// GX display list, size + data. The iterator writes the list (read from a file) and finalizes it, padded to 32 bytes
// as GX requires.
class Asura_GX_DisplayList {
public:
    class Iterator {
    public:
        Iterator(Asura_GX_DisplayList &xList) : m_pucCurrent(xList.m_pucData) {}
        // Writes a byte or a halfword and moves past it.
        void WriteU8(unsigned char ucValue)
        {
            *m_pucCurrent = ucValue;
            m_pucCurrent += 1;
        }
        void WriteU16(unsigned short usValue)
        {
            *(unsigned short *)m_pucCurrent = usValue;
            m_pucCurrent += 2;
        }
        void ReadFromFile(int iFileHandle, unsigned int uSize);
        void Finalize(Asura_GX_DisplayList &xList, bool bPadTo32);

        unsigned char *m_pucCurrent;   // 0x00 the write position
    };

    Asura_GX_DisplayList() : m_uSize(0), m_pucData(0) {}

    unsigned int m_uSize;              // 0x00
    unsigned char *m_pucData;          // 0x04 the start of the list
};

// Display-list memory block, allocated with an optional pad to 32 bytes.
class Asura_GX_DisplayListBlock : public Asura_GX_DisplayList {
public:
    // Hands out the block's memory to display lists one after another.
    class Iterator {
    public:
        Iterator(Asura_GX_DisplayListBlock &xBlock) : m_pucCurrent(xBlock.m_pucData) {}
        // The next uSize bytes of the block.
        void *Allocate(const unsigned int &uSize)
        {
            unsigned char *pucData = m_pucCurrent;
            m_pucCurrent += uSize;
            return pucData;
        }
        void Finalize(Asura_GX_DisplayListBlock &xBlock);

        unsigned char *m_pucCurrent;   // 0x00 the next free byte
    };

    Asura_GX_DisplayListBlock() {}
    ~Asura_GX_DisplayListBlock() { Release(); }
    void Initialise(unsigned int uSize, bool bPadTo32);
    void Release();
};

#endif
