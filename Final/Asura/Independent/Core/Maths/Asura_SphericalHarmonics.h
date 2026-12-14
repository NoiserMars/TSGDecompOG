#ifndef ASURA_SPHERICALHARMONICS_H
#define ASURA_SPHERICALHARMONICS_H

// Second-order spherical-harmonic lighting coefficients, four each for red, green, blue; also readable as one
// array of twelve.
class Asura_SphericalHarmonics_Order2_RGB {
public:
    void Zero()
    {
        for (int i = 0; i < 4; i++) {
            m_afRedCoefficients[i] = 0.0f;
            m_afGreenCoefficients[i] = 0.0f;
            m_afBlueCoefficients[i] = 0.0f;
        }
    }
    // NOTE: written out, not looped, as in the original.
    Asura_SphericalHarmonics_Order2_RGB &operator+=(const Asura_SphericalHarmonics_Order2_RGB &xOther)
    {
        m_afRedCoefficients[0] += xOther.m_afRedCoefficients[0];
        m_afGreenCoefficients[0] += xOther.m_afGreenCoefficients[0];
        m_afBlueCoefficients[0] += xOther.m_afBlueCoefficients[0];
        m_afRedCoefficients[1] += xOther.m_afRedCoefficients[1];
        m_afGreenCoefficients[1] += xOther.m_afGreenCoefficients[1];
        m_afBlueCoefficients[1] += xOther.m_afBlueCoefficients[1];
        m_afRedCoefficients[2] += xOther.m_afRedCoefficients[2];
        m_afGreenCoefficients[2] += xOther.m_afGreenCoefficients[2];
        m_afBlueCoefficients[2] += xOther.m_afBlueCoefficients[2];
        m_afRedCoefficients[3] += xOther.m_afRedCoefficients[3];
        m_afGreenCoefficients[3] += xOther.m_afGreenCoefficients[3];
        m_afBlueCoefficients[3] += xOther.m_afBlueCoefficients[3];
        return *this;
    }
    void ScaledAdd(const Asura_SphericalHarmonics_Order2_RGB &xOther, const float fScale)
    {
        for (int i = 0; i < 4; i++) {
            m_afRedCoefficients[i] += fScale * xOther.m_afRedCoefficients[i];
            m_afGreenCoefficients[i] += fScale * xOther.m_afGreenCoefficients[i];
            m_afBlueCoefficients[i] += fScale * xOther.m_afBlueCoefficients[i];
        }
    }
    void Scale(const float fScale)
    {
        for (int i = 0; i < 4; i++) {
            m_afRedCoefficients[i] *= fScale;
            m_afGreenCoefficients[i] *= fScale;
            m_afBlueCoefficients[i] *= fScale;
        }
    }
    union {
        struct {
            float m_afRedCoefficients[4];     // 0x00
            float m_afGreenCoefficients[4];   // 0x10
            float m_afBlueCoefficients[4];    // 0x20
        };
        struct {
            float m_afCoefficient[12];
        };
    };
};
typedef char AsuraSphericalHarmonicsOrder2RGBSize[sizeof(Asura_SphericalHarmonics_Order2_RGB) == 48 ? 1 : -1];

#endif
