#ifndef ASURA_DECAL_HANDLER_H
#define ASURA_DECAL_HANDLER_H

// Owns the chain of decal buffers; the platform renders them.
#include "Asura_Platform_MemoryManagement.h"

// Decal buffer. Only the virtual dtor is declared.
class Asura_DecalBuffer {
public:
    virtual ~Asura_DecalBuffer();
};

// Holds the first decal buffer, deletes it on destruction.
class Asura_Decal_Handler {
public:
    Asura_Decal_Handler() : m_pxFirstDecalBuffer(0) {}
    ~Asura_Decal_Handler()
    {
        delete m_pxFirstDecalBuffer;
        m_pxFirstDecalBuffer = 0;
    }
    void Platform_Render();

    Asura_DecalBuffer *m_pxFirstDecalBuffer; // 0x00
};

typedef char AsuraDecalHandlerSize[sizeof(Asura_Decal_Handler) == 4 ? 1 : -1];

#endif
