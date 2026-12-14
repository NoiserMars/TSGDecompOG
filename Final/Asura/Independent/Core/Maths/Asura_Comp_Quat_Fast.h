#ifndef ASURA_COMP_QUAT_FAST_H
#define ASURA_COMP_QUAT_FAST_H

// Compressed quaternion codecs: fast 32-bit format and the older angle-based one.
#include "Asura_StreamValueViews.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_RoundToInt.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "MSL_math.h"

// Fast compressed quat unpack. Three 10-bit components (bits 31..22, 21..12, 11..2), each scaled by sqrt(2) / 1022
// and offset by -1 / sqrt(2); bits 1..0 hold the position of the first of them. The dropped (largest) component is
// rebuilt from unit length.
inline void Asura_Comp_Quat_Fast::ToQuat(Asura_Quat &xQuat) const
{
    unsigned int uIndex = uBits & 3;
    float fA = (float)(uBits >> 22) * 0.0013837706f - 0.70710677f;
    float fB = (float)((uBits >> 12) & 0x3ff) * 0.0013837706f - 0.70710677f;
    float fC = (float)((uBits >> 2) & 0x3ff) * 0.0013837706f - 0.70710677f;
    float fD = 1.0f - fA * fA - fB * fB - fC * fC;
    fD = fD > 0.0f ? AsuraPlatformSqrt(fD) : 0.0f;
    float *pfQuat = &xQuat.x;
    pfQuat[uIndex & 3] = fA;
    pfQuat[(uIndex + 1) & 3] = fB;
    pfQuat[(uIndex + 2) & 3] = fC;
    pfQuat[(uIndex + 3) & 3] = fD;
}

// Pack: drop the largest component (flip the sign of the rest to make it non-negative), store the other three in
// 10 bits each.
inline void Asura_Comp_Quat_Fast::FromQuat(const Asura_Quat &xQuat)
{
    float fAbsW = Asura_Maths::Abs(xQuat.w);
    float fAbsZ = Asura_Maths::Abs(xQuat.z);
    float fAbsY = Asura_Maths::Abs(xQuat.y);
    float fAbsX = Asura_Maths::Abs(xQuat.x);
    float afAbs[4] = { fAbsX, fAbsY, fAbsZ, fAbsW };
    float fMax = Asura_Maths::Max(Asura_Maths::Max(afAbs[0], afAbs[1]), Asura_Maths::Max(afAbs[2], afAbs[3]));
    if (fMax == afAbs[0])
        uBits = 1;
    else if (fMax == afAbs[1])
        uBits = 2;
    else if (fMax == afAbs[2])
        uBits = 3;
    else if (fMax == afAbs[3])
        uBits = 0;
    const float *pfQuat = &xQuat.x;
    float fA = pfQuat[uBits & 3];
    float fB = pfQuat[(uBits + 1) & 3];
    float fC = pfQuat[(uBits + 2) & 3];
    if (pfQuat[(uBits + 3) & 3] < 0.0f) {
        fA = -fA;
        fB = -fB;
        fC = -fC;
    }
    uBits |= RoundToInt((fA + 0.70710677f) * 722.66315f) << 22;
    uBits |= RoundToInt((fB + 0.70710677f) * 722.66315f) << 12;
    uBits |= RoundToInt((fC + 0.70710677f) * 722.66315f) << 2;
}

// Old format unpack. Two 9-bit angles in bits 28..20 and 19..11 (steps of pi / 512, clamped to pi / 2); w in the low
// 11 bits (steps of 1 / 1024, 1 or more = identity); signs of x, y, z in bits 31, 30, 29. Direction scaled to unit
// length.
inline void Asura_Comp_Quat::ToQuat(Asura_Quat &xQuat) const
{
    float fPhi = 0.0061359233f * (float)((uBits >> 20) & 0x1ff);
    if (fPhi > 1.5708f) fPhi = 1.5708f;
    float fTheta = 0.0061359233f * (float)((uBits >> 11) & 0x1ff);
    if (fTheta > 1.5708f) fTheta = 1.5708f;
    xQuat.w = 0.0009765625f * (float)(uBits & 0x7ff);
    if (xQuat.w >= 1.0f) {
        xQuat.x = 0.0f;
        xQuat.y = 0.0f;
        xQuat.z = 0.0f;
        xQuat.w = 1.0f;
    } else {
        float fCosTheta = cosf(fTheta);
        xQuat.x = fCosTheta * sinf(fPhi);
        xQuat.y = sinf(fTheta);
        xQuat.z = fCosTheta * cosf(fPhi);
        if (uBits & 0x80000000) xQuat.x = -xQuat.x;
        if (uBits & 0x40000000) xQuat.y = -xQuat.y;
        if (uBits & 0x20000000) xQuat.z = -xQuat.z;
        float fScale = AsuraPlatformSqrt(1.0f - xQuat.w * xQuat.w);
        xQuat.x *= fScale;
        xQuat.y *= fScale;
        xQuat.z *= fScale;
    }
}

inline Asura_Comp_Quat_Fast::Asura_Comp_Quat_Fast(const Asura_Quat &xQuat)
{
    FromQuat(xQuat);
}

#endif
