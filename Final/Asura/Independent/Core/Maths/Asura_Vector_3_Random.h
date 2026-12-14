#ifndef ASURA_VECTOR_3_RANDOM_H
#define ASURA_VECTOR_3_RANDOM_H
// Random vectors from a random generator.
#include "Asura_Vector_3.h"
#include "Asura_Random.h"
#include "Asura_PlatformSqrt.h"
// Picks components in [-1, 1) until the vector is inside the unit sphere.
inline Asura_Vector_3 &Asura_Vector_3::RandomVector(Asura_RandomGenerator *pxRNG)
{
    do {
        x = pxRNG->GetFloat(-1.0f, 1.0f);
        y = pxRNG->GetFloat(-1.0f, 1.0f);
        z = pxRNG->GetFloat(-1.0f, 1.0f);
    } while (x * x + y * y + z * z > 1.0f);
    return *this;
}
// Random vector inside the unit sphere (very short ones rejected), normalised.
inline Asura_Vector_3 &Asura_Vector_3::RandomDirection(Asura_RandomGenerator *pxRNG)
{
    float fLengthSquared;
    do {
        x = pxRNG->GetFloat(-1.0f, 1.0f);
        y = pxRNG->GetFloat(-1.0f, 1.0f);
        z = pxRNG->GetFloat(-1.0f, 1.0f);
        fLengthSquared = x * x + y * y + z * z;
    } while (fLengthSquared > 1.0f || fLengthSquared < 0.01f);
    float fLength = AsuraPlatformSqrt(fLengthSquared);
    float fInverse = 1.0f / fLength;
    x *= fInverse;
    y *= fInverse;
    z *= fInverse;
    return *this;
}

#endif
