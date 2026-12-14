#ifndef ASURA_VECTOR_3_H
#define ASURA_VECTOR_3_H

// Three-component vector. Most ops go through the SDK's paired-single vector routines.
#include "RVL_Mtx.h"
class Asura_Matrix_3x3;
class Asura_RandomGenerator;
class Asura_AVector3;
//-----------------------------------------------------------------------------
// Purpose: Three-component vector: arithmetic, cross (^) and dot (*) products, normalisation, element access.
//-----------------------------------------------------------------------------
class Asura_Vector_3 {
public:
    float x, y, z;   // 0x00, 0x04, 0x08
    Asura_Vector_3() {}
    Asura_Vector_3(const Asura_Vector_3 &other) : x(other.x), y(other.y), z(other.z) {}
    Asura_Vector_3 &operator=(const Asura_Vector_3 &other) {
        x = other.x; y = other.y; z = other.z; return *this;
    }
    // Vector * matrix is defined in Asura_Matrix_3x3.h, where the matrix is complete.
    Asura_Vector_3 operator-(const Asura_Vector_3 &xRetVal) const;
    Asura_Vector_3 operator+(const Asura_Vector_3 &xRetVal) const;
    Asura_Vector_3 operator-() const;
    Asura_Vector_3 operator*(float xRetVal) const;
    Asura_Vector_3 operator*(const Asura_Matrix_3x3 &matrix) const;
    Asura_Vector_3 &operator+=(const Asura_Vector_3 &other);
    Asura_Vector_3 &operator-=(const Asura_Vector_3 &other);
    Asura_Vector_3 &operator*=(float scale);
    Asura_Vector_3 &operator/=(float divisor);
    Asura_Vector_3 operator/(float divisor) const;
    float Normalise();
    float MagnitudeSquared() const;
    float Magnitude() const;
    // operator== is exact; ApproximatelyEquals compares the squared distance with fEpsilon.
    bool operator==(const Asura_Vector_3 &other) const;
    bool operator!=(const Asura_Vector_3 &other) const;
    bool ApproximatelyEquals(const Asura_Vector_3 &other, float fEpsilon) const;
    float operator*(const Asura_Vector_3 &other) const;
    // Defined in Asura_Vector_3_Random.h.
    Asura_Vector_3 &RandomDirection(Asura_RandomGenerator *pxRNG);
    Asura_Vector_3 &RandomVector(Asura_RandomGenerator *pxRNG);
    Asura_Vector_3(float a, float b, float c) { x = a; y = b; z = c; }
    explicit Asura_Vector_3(const float *values) : x(values[0]), y(values[1]), z(values[2]) {}
    // Defined in Asura_AVector3.h, where the aligned vector is complete.
    Asura_Vector_3(const Asura_AVector3 &xVector);
    Asura_Vector_3 &operator=(const Asura_AVector3 &xVector);
    Asura_Vector_3 operator^(const Asura_Vector_3 &other) const;   // cross product
    float GetX() const { return x; }
    float GetY() const { return y; }
    float GetZ() const { return z; }
    void SetY(float fY) { y = fY; }
    void Zero() { x = y = z = 0.0f; }
    void Lerp(const Asura_Vector_3 &xOther, const float fT);
    float &operator[](unsigned int uIndex) { return (&x)[uIndex]; }
    float operator[](unsigned int uIndex) const { return (&x)[uIndex]; }
};
inline Asura_Vector_3 Asura_Vector_3::operator^(const Asura_Vector_3 &other) const
{
    Asura_Vector_3 result;
    PSVECCrossProduct((const Vec *)this, (const Vec *)&other, (Vec *)&result);
    return result;
}
inline Asura_Vector_3 Asura_Vector_3::operator+(const Asura_Vector_3 &other) const
{
    Asura_Vector_3 xRetVal;
    PSVECAdd((const Vec *)this, (const Vec *)&other, (Vec *)&xRetVal);
    return xRetVal;
}
inline Asura_Vector_3 Asura_Vector_3::operator-(const Asura_Vector_3 &v) const
{
    Asura_Vector_3 xRetVal;
    PSVECSubtract((const Vec *)this, (const Vec *)&v, (Vec *)&xRetVal);
    return xRetVal;
}
inline Asura_Vector_3 Asura_Vector_3::operator-() const
{
    return Asura_Vector_3(-x, -y, -z);
}
inline Asura_Vector_3 Asura_Vector_3::operator*(float scale) const
{
    Asura_Vector_3 xRetVal;
    PSVECScale((const Vec *)this, (Vec *)&xRetVal, scale);
    return xRetVal;
}
inline Asura_Vector_3 &Asura_Vector_3::operator+=(const Asura_Vector_3 &other)
{
    PSVECAdd((const Vec *)this, (const Vec *)&other, (Vec *)this);
    return *this;
}
inline Asura_Vector_3 &Asura_Vector_3::operator-=(const Asura_Vector_3 &other)
{
    PSVECSubtract((const Vec *)this, (const Vec *)&other, (Vec *)this);
    return *this;
}
inline Asura_Vector_3 &Asura_Vector_3::operator*=(float scale)
{
    PSVECScale((const Vec *)this, (Vec *)this, scale);
    return *this;
}
inline Asura_Vector_3 &Asura_Vector_3::operator/=(float divisor)
{
    PSVECScale((const Vec *)this, (Vec *)this, 1.0f / divisor);
    return *this;
}
inline Asura_Vector_3 Asura_Vector_3::operator/(float divisor) const
{
    Asura_Vector_3 result;
    PSVECScale((const Vec *)this, (Vec *)&result, 1.0f / divisor);
    return result;
}
inline float Asura_Vector_3::Normalise()
{
    float fMag = PSVECMag((const Vec *)this);
    if (fMag == 0.0f) return fMag;
    PSVECScale((const Vec *)this, (Vec *)this, 1.0f / fMag);
    return fMag;
}
inline float Asura_Vector_3::MagnitudeSquared() const
{
    return PSVECSquareMag((const Vec *)this);
}

inline float Asura_Vector_3::Magnitude() const
{
    return PSVECMag((const Vec *)this);
}

inline bool Asura_Vector_3::operator==(const Asura_Vector_3 &other) const
{
    return x == other.x && y == other.y && z == other.z;
}

inline bool Asura_Vector_3::ApproximatelyEquals(const Asura_Vector_3 &other, float fEpsilon) const
{
    return PSVECSquareDistance((const Vec *)this, (const Vec *)&other) < fEpsilon;
}

inline bool Asura_Vector_3::operator!=(const Asura_Vector_3 &other) const
{
    return x != other.x || y != other.y || z != other.z;
}

inline float Asura_Vector_3::operator*(const Asura_Vector_3 &other) const
{
    return PSVECDotProduct((const Vec *)this, (const Vec *)&other);
}

#endif
