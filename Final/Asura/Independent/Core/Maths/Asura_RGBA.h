#ifndef ASURA_RGBA_H
#define ASURA_RGBA_H

// Colour as four floats, RGBA.
class Asura_RGBA {
public:
    float m_fR, m_fG, m_fB, m_fA;
    Asura_RGBA() {}
    Asura_RGBA(float r, float g, float b, float a) : m_fR(r), m_fG(g), m_fB(b), m_fA(a) {}
    // A colour packed as 0xAARRGGBB.
    Asura_RGBA(unsigned int uColour) { FromUIntARGB(uColour); }
    // NOTE: copies member by member, as float values.
    Asura_RGBA(const Asura_RGBA &xOther) : m_fR(xOther.m_fR), m_fG(xOther.m_fG), m_fB(xOther.m_fB), m_fA(xOther.m_fA) {}
    void Set(float fR, float fG, float fB, float fA)
    {
        m_fR = fR;
        m_fG = fG;
        m_fB = fB;
        m_fA = fA;
    }
    // Unpacks a 0xAARRGGBB colour, blue from the low byte first.
    Asura_RGBA &FromUIntARGB(unsigned int uARGB)
    {
        m_fB = (int)(uARGB & 0xFF) / 255.0f;
        uARGB >>= 8;
        m_fG = (int)(uARGB & 0xFF) / 255.0f;
        uARGB >>= 8;
        m_fR = (int)(uARGB & 0xFF) / 255.0f;
        uARGB >>= 8;
        m_fA = (int)(uARGB & 0xFF) / 255.0f;
        return *this;
    }
    // Unpacks a 0xRRGGBBAA colour, alpha from the low byte first.
    Asura_RGBA &FromUIntRGBA(unsigned int uColour)
    {
        m_fA = (int)(uColour & 0xFF) / 255.0f;
        uColour >>= 8;
        m_fB = (int)(uColour & 0xFF) / 255.0f;
        uColour >>= 8;
        m_fG = (int)(uColour & 0xFF) / 255.0f;
        uColour >>= 8;
        m_fR = (int)(uColour & 0xFF) / 255.0f;
        return *this;
    }
    Asura_RGBA operator+(const Asura_RGBA &xOther) const
    {
        return Asura_RGBA(m_fR + xOther.m_fR, m_fG + xOther.m_fG, m_fB + xOther.m_fB, m_fA + xOther.m_fA);
    }
    Asura_RGBA operator*(float fScale) const
    {
        return Asura_RGBA(m_fR * fScale, m_fG * fScale, m_fB * fScale, m_fA * fScale);
    }
    // Packs to 0xRRGGBBAA: each channel optionally clamped to 0..1, then scaled to 0..255 and rounded. Defined where
    // it's used.
    unsigned int ToUIntRGBA(bool bClamp) const;
};

#endif
