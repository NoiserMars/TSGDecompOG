#ifndef ASURA_PLATFORMSQRT_H
#define ASURA_PLATFORMSQRT_H

// Platform sqrt = inverse of the shared reciprocal sqrt; zero for zero.
// NOTE: a conditional expression, since that's the shape of the game's code where it's inlined.
#include "Asura_Vector_2.h"   // AsuraVector2ReciprocalSqrt

inline float AsuraPlatformSqrt(float fValue)
{
    return fValue ? 1.0f / AsuraVector2ReciprocalSqrt(fValue) : 0.0f;
}

#endif
