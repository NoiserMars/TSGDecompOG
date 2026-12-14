#ifndef ASURA_AVECTOR3_H
#define ASURA_AVECTOR3_H

// Aligned 3-component vector for the maths and physics code. Only the members its users need are declared.
#include "Asura_Vector_3.h"
#include "Asura_Vector_2.h"   // AsuraVector2ReciprocalSqrt

// Float 3-vector: usual arithmetic, ^ = cross product, * = dot product.
class Asura_AVector3 {
public:
    Asura_AVector3() {}
    Asura_AVector3(float fX, float fY, float fZ)
    {
        m_fX = fX;
        m_fY = fY;
        m_fZ = fZ;
    }
    Asura_AVector3(const Asura_Vector_3 &xVector) : m_fX(xVector.x), m_fY(xVector.y), m_fZ(xVector.z) {}
    // Sets every component to zero.
    void Zero() { m_fX = m_fY = m_fZ = 0.0f; }
    // Copies the components straight from an Asura_Vector_3.
    Asura_AVector3 &operator=(const Asura_Vector_3 &xVector)
    {
        m_fX = xVector.x;
        m_fY = xVector.y;
        m_fZ = xVector.z;
        return *this;
    }
    float GetX() const { return m_fX; }
    float GetY() const { return m_fY; }
    float GetZ() const { return m_fZ; }
    void SetX(float fX) { m_fX = fX; }
    void SetY(float fY) { m_fY = fY; }
    void SetZ(float fZ) { m_fZ = fZ; }
    // The component by index: 0, 1 or 2 for X, Y or Z.
    float GetElement(const unsigned int uElement) const
    {
        switch (uElement) {
        case 0: return m_fX;
        case 1: return m_fY;
        default: return m_fZ;
        }
    }
    Asura_AVector3 operator+(const Asura_AVector3 &xOther) const
    {
        return Asura_AVector3(m_fX + xOther.m_fX, m_fY + xOther.m_fY, m_fZ + xOther.m_fZ);
    }
    Asura_AVector3 operator-(const Asura_AVector3 &xOther) const
    {
        return Asura_AVector3(m_fX - xOther.m_fX, m_fY - xOther.m_fY, m_fZ - xOther.m_fZ);
    }
    // The cross product.
    Asura_AVector3 operator^(const Asura_AVector3 &xOther) const
    {
        return Asura_AVector3(m_fY * xOther.m_fZ - m_fZ * xOther.m_fY, m_fZ * xOther.m_fX - m_fX * xOther.m_fZ,
                              m_fX * xOther.m_fY - m_fY * xOther.m_fX);
    }
    // The dot product.
    float operator*(const Asura_AVector3 &xOther) const
    {
        return m_fX * xOther.m_fX + m_fY * xOther.m_fY + m_fZ * xOther.m_fZ;
    }
    Asura_AVector3 operator*(float fScale) const
    {
        return Asura_AVector3(m_fX * fScale, m_fY * fScale, m_fZ * fScale);
    }
    Asura_AVector3 &operator+=(const Asura_AVector3 &xOther)
    {
        m_fX += xOther.m_fX;
        m_fY += xOther.m_fY;
        m_fZ += xOther.m_fZ;
        return *this;
    }
    Asura_AVector3 operator-() const
    {
        return Asura_AVector3(-m_fX, -m_fY, -m_fZ);
    }
    // True when the squared distance to xOther is below fEpsilon.
    bool ApproximatelyEquals(const Asura_AVector3 &xOther, float fEpsilon) const
    {
        Asura_AVector3 xDiff;
        xDiff.m_fX = m_fX - xOther.m_fX;
        xDiff.m_fY = m_fY - xOther.m_fY;
        xDiff.m_fZ = m_fZ - xOther.m_fZ;
        return xDiff.MagnitudeSquared() < fEpsilon;
    }
    Asura_AVector3 &operator-=(const Asura_AVector3 &xOther)
    {
        m_fX -= xOther.m_fX;
        m_fY -= xOther.m_fY;
        m_fZ -= xOther.m_fZ;
        return *this;
    }
    Asura_AVector3 &operator/=(float fDivisor)
    {
        float fInverse = 1.0f / fDivisor;
        m_fX *= fInverse;
        m_fY *= fInverse;
        m_fZ *= fInverse;
        return *this;
    }
    Asura_AVector3 &operator*=(const float fScale)
    {
        m_fX *= fScale;
        m_fY *= fScale;
        m_fZ *= fScale;
        return *this;
    }
    float SquaredLength() const
    {
        float fResult = m_fX * m_fX + m_fY * m_fY + m_fZ * m_fZ;
        return fResult;
    }
    float MagnitudeSquared() const
    {
        float fResult = m_fX * m_fX + m_fY * m_fY + m_fZ * m_fZ;
        return fResult;
    }
    // An exact component-wise compare.
    bool operator==(const Asura_AVector3 &xOther) const
    {
        return m_fX == xOther.m_fX && m_fY == xOther.m_fY && m_fZ == xOther.m_fZ;
    }
    // Normalises the vector (unless it is zero) and returns its old length.
    float NormaliseReturningMagnitude()
    {
        float fMagnitude = Magnitude();
        if (fMagnitude == 0.0f)
            return fMagnitude;
        m_fX *= 1.0f / fMagnitude;
        m_fY *= 1.0f / fMagnitude;
        m_fZ *= 1.0f / fMagnitude;
        return fMagnitude;
    }
    // The length, through the hardware reciprocal-square-root estimate with one refinement step.
    float Magnitude() const
    {
        float fMagnitudeSquared = SquaredLength();
        return fMagnitudeSquared ? 1.0f / AsuraVector2ReciprocalSqrt(fMagnitudeSquared) : 0.0f;
    }
    // Scales the vector to unit length; a zero vector is left alone.
    void Normalise()
    {
        float fMagnitude = Magnitude();
        if (fMagnitude == 0.0f) return;
        float fInverse = 1.0f / fMagnitude;
        m_fX *= fInverse;
        m_fY *= fInverse;
        m_fZ *= fInverse;
    }

    // NOTE: components sit in an anonymous struct so the compiler copies the vector as whole words, like the original.
    struct {
        float m_fX;     // 0x00
        float m_fY;     // 0x04
        float m_fZ;     // 0x08
    };
};

typedef char AsuraAVector3Size[sizeof(Asura_AVector3) == 12 ? 1 : -1];

// Copies the components one by one.
inline Asura_Vector_3::Asura_Vector_3(const Asura_AVector3 &xVector)
{
    x = xVector.GetX();
    y = xVector.GetY();
    z = xVector.GetZ();
}

inline Asura_Vector_3 &Asura_Vector_3::operator=(const Asura_AVector3 &xVector)
{
    x = xVector.GetX();
    y = xVector.GetY();
    z = xVector.GetZ();
    return *this;
}

#endif
