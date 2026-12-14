#ifndef ASURA_QUAT_SLERP_H
#define ASURA_QUAT_SLERP_H

// Quaternion interpolation and the operations it uses.
#include "Asura_StreamValueViews.h"
#include "Asura_PlatformSqrt.h"
#include "MSL_math.h"

inline Asura_Quat Asura_Quat::operator*(float fScale) const
{
    return Asura_Quat(x * fScale, y * fScale, z * fScale, w * fScale);
}

inline Asura_Quat Asura_Quat::operator+(const Asura_Quat &xOther) const
{
    return Asura_Quat(x + xOther.x, y + xOther.y, z + xOther.z, w + xOther.w);
}

inline float Asura_Quat::Dot(const Asura_Quat &xOther) const
{
    return x * xOther.x + y * xOther.y + z * xOther.z + w * xOther.w;
}

// Normalise; a zero quat is left alone.
inline void Asura_Quat::Normalise()
{
    float fMagnitude = AsuraPlatformSqrt(x * x + y * y + z * z + w * w);
    if (fMagnitude != 0.0f) {
        float fInverse = 1.0f / fMagnitude;
        x *= fInverse;
        y *= fInverse;
        z *= fInverse;
        w *= fInverse;
    }
}

// Slerp input1 -> input2 by l along the shorter arc. Nearly equal inputs blend linearly. Result normalised.
inline void Asura_Quat::Slerp(const Asura_Quat &input1, const Asura_Quat &input2, float l)
{
    float sclp, sclq;

    float cosom;
    float omega, sinom;
    bool bNegateInput2;

    cosom = input1.Dot(input2);

    if (cosom > 0.0f) {
        bNegateInput2 = false;
    } else {
        bNegateInput2 = true;
        cosom = -cosom;
    }

    if (cosom < 0.9994507f) {
        omega = acosf(cosom);
        sinom = sinf(omega);

        sclp = sinf((1.0f - l) * omega) / sinom;
        sclq = sinf(l * omega) / sinom;
    } else {
        sclp = 1.0f - l;
        sclq = l;
    }

    if (bNegateInput2) sclq = -sclq;

    *this = input1 * sclp + input2 * sclq;
    Normalise();
}

#endif
