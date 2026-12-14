#ifndef ASURA_STATICCORONA_SYSTEM_H
#define ASURA_STATICCORONA_SYSTEM_H

// Static (level-placed) coronas.
#include "Asura_Vector_3.h"
// Level-placed corona: colour, radius, texture, position, direction, flags.
class Asura_StaticCorona {
public:
    void Initialise();
    void UpdateCorona();
    void DeleteCorona();
    const Asura_StaticCorona &operator=(const Asura_StaticCorona &xCorona);

    float m_fRed;                        // 0x00
    float m_fGreen;                      // 0x04
    float m_fBlue;                       // 0x08
    float m_fRadius;                     // 0x0C
    int m_iTextureID;                    // 0x10
    float m_fVolumetricDepthScale;       // 0x14
    Asura_Vector_3 m_xPosition;          // 0x18
    Asura_Vector_3 m_xDirection;         // 0x24
    union {
        unsigned int m_uFlags;           // 0x30
        struct {
            unsigned int m_bUseDirectionEffect : 1;
            unsigned int m_bDontFadeWithDistance : 1;
            unsigned int m_bDontFadeNear : 1;
            unsigned int m_bUseModuleLinking : 1;
            unsigned int m_uSpareBits : 27;
            unsigned int m_bNotAllocated : 1;
        };
    };
    int m_iCoronaHandle;                 // 0x34
};
typedef char AsuraStaticCoronaSize[sizeof(Asura_StaticCorona) == 56 ? 1 : -1];

// The level's static coronas, in an array that grows as coronas load.
class Asura_StaticCorona_Handler {
public:
    void Initialise();
    void Shutdown();
    void Reset();
    int AllocateOnLoad(int iNumberOfCoronas);
    bool IncreaseAllocation(int iAmount);
    Asura_StaticCorona *GetCorona(int iIndex);

private:
    int m_iArraySize;                    // 0x00
    int m_iNumberOfCoronas;              // 0x04
    Asura_StaticCorona *m_pxCoronas;     // 0x08
};
// Static-corona system and its one handler.
class Asura_StaticCorona_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();

    static Asura_StaticCorona_Handler s_xHandler;
};

#endif
