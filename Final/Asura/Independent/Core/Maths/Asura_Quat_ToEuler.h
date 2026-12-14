#ifndef ASURA_QUAT_TOEULER_H
#define ASURA_QUAT_TOEULER_H

// Asura_Quat::ToEuler.
#include "Asura_StreamValueViews.h"
#include "Asura_Maths_Scalar.h"
// Pitch from the sine (held at a right angle once the sine reaches one); heading and roll from their tangents.
inline void Asura_Quat::ToEuler(Asura_Euler_3 &xEuler) const
{
    float xx = x * x;
    float yy = y * y;
    float yz = y * z;
    float wx = w * x;
    float zz = z * z;
    float xy = x * y;
    float xz = x * z;
    float wy = w * y;
    float wz = w * z;

    float fSinPitch = 2.0f * (wx - yz);
    if (fSinPitch <= -1.0f)
        xEuler.x = -1.5707964f;
    else if (fSinPitch >= 1.0f)
        xEuler.x = 1.5707964f;
    else
        xEuler.x = Asura_Maths::ArcSine(fSinPitch);
    xEuler.y = Asura_Maths::ArcTangent(2.0f * (xz + wy), 1.0f - 2.0f * (xx + yy));
    xEuler.z = Asura_Maths::ArcTangent(2.0f * (xy + wz), 1.0f - 2.0f * (xx + zz));
}

#endif
