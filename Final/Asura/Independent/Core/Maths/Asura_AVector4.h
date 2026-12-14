#ifndef ASURA_AVECTOR4_H
#define ASURA_AVECTOR4_H

// Aligned four-component float vector. Only the ctors its users need are declared.
class Asura_AVector4 {
public:
    Asura_AVector4() {}
    Asura_AVector4(float fX, float fY, float fZ, float fW)
    {
        m_fX = fX;
        m_fY = fY;
        m_fZ = fZ;
        m_fW = fW;
    }
    // NOTE: plain members (unlike Asura_AVector3), so copies move floats, not words.
    float m_fX;     // 0x00
    float m_fY;     // 0x04
    float m_fZ;     // 0x08
    float m_fW;     // 0x0C
};
typedef char AsuraAVector4Size[sizeof(Asura_AVector4) == 16 ? 1 : -1];

#endif
