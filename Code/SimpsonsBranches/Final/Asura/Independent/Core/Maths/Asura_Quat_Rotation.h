#ifndef ASURA_QUAT_ROTATION_H
#define ASURA_QUAT_ROTATION_H

// Quat rotation helpers: rotation about an axis, quat product.
#include "Asura_StreamValueViews.h"
#include "MSL_math.h"

// A rotation by an angle about an axis.
inline void Asura_Quat::FromRotation(float angle, const Asura_Vector_3 &axis)
{
    angle *= 0.5f;
    float s = sinf(angle);
    x = axis.x * s;
    y = axis.y * s;
    z = axis.z * s;
    w = cosf(angle);
}

// Rotation from Euler angles (x, then y, then z) via the half-angle sines and cosines.
inline void Asura_Quat::FromEuler(const Asura_Euler_3 &e)
{
    float fHalfAngle = 0.5f * e.x;
    float fSinX = sin(fHalfAngle);
    float fCosX = cos(fHalfAngle);
    fHalfAngle = 0.5f * e.y;
    float fSinY = sin(fHalfAngle);
    float fCosY = cos(fHalfAngle);
    fHalfAngle = 0.5f * e.z;
    float fSinZ = sin(fHalfAngle);
    float fCosZ = cos(fHalfAngle);
    w = fCosZ * (fCosX * fCosY) + fSinZ * (fSinX * fSinY);
    x = fCosZ * (fSinX * fCosY) + fSinZ * (fCosX * fSinY);
    y = fCosZ * (fCosX * fSinY) - fSinZ * (fSinX * fCosY);
    z = fSinZ * (fCosX * fCosY) - fCosZ * (fSinX * fSinY);
}

inline Asura_Quat::Asura_Quat(const Asura_Euler_3 &xEuler)
{
    FromEuler(xEuler);
}

// Quat product. Vector part v1 * q.w + v2 * w + v1 x v2, scalar part w * q.w - v1 . v2.
inline Asura_Quat Asura_Quat::operator*(const Asura_Quat &q) const
{
    Asura_Vector_3 v1(x, y, z);
    Asura_Vector_3 v2(q.x, q.y, q.z);
    Asura_Vector_3 temp = v1 * q.w + v2 * w + (v1 ^ v2);

    return Asura_Quat(temp.x, temp.y, temp.z, w * q.w - v1 * v2);
}

#endif
