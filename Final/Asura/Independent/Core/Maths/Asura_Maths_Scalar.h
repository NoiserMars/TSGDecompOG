#ifndef ASURA_MATHS_SCALAR_H
#define ASURA_MATHS_SCALAR_H

// Platform maths scalar helpers: absolute value, sign, arc sine, arc tangent.
// NOTE: separate from Asura_Maths.h so only the files that use them include them.
#include "MSL_math.h"

namespace Asura_Maths {
    // NOTE: volatile asm fabs; the loads after it stay after it.
#if defined(__GNUC__)   // the GCC source check has no CodeWarrior inline assembly
    static float Abs(float fValue) { return __builtin_fabsf(fValue); }
#else
    static inline float Abs(register float fValue)
    {
        float fRetVal;
        asm volatile ("fabs %0, %1" : "=f"(fRetVal) : "f"(fValue));
        return fRetVal;
    }
#endif
    // 1 if positive, -1 if negative, else 0.
    static inline float Sign(float fValue)
    {
        if (fValue > 0.0f) return 1.0f;
        if (fValue < 0.0f) return -1.0f;
        return 0.0f;
    }
    static inline float ArcSine(float fValue)
    {
        return (float)asin(fValue);
    }
    static inline float ArcTangent(float fY, float fX)
    {
        return (float)atan2(fY, fX);
    }
}

#endif
