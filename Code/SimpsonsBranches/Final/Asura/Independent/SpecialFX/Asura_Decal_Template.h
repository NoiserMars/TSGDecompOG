#ifndef ASURA_DECAL_TEMPLATE_H
#define ASURA_DECAL_TEMPLATE_H

// Texture area and size of one kind of decal.
// Per template: texture coords and their extent, decal height / width / depth, texture, flags.
class Asura_Decal_Template {
public:
    float m_fU;            // 0x00
    float m_fV;            // 0x04
    float m_fDeltaU;       // 0x08
    float m_fDeltaV;       // 0x0C
    float m_fHeight;       // 0x10
    float m_fWidth;        // 0x14
    float m_fDepth;        // 0x18
    int m_iTextureIndex;   // 0x1C
    unsigned int m_uFlags; // 0x20
};

#endif
