#ifndef ASURA_MATHS_SQRT_H
#define ASURA_MATHS_SQRT_H

// Platform maths square root: reciprocal of the refined reciprocal square root estimate.
#include "Asura_Vector_2.h"

namespace Asura_Maths {
    static inline float Sqrt(float fValue)
    {
        float fResult = 0.0f;
        if (fValue != fResult)
            fResult = 1.0f / AsuraVector2ReciprocalSqrt(fValue);
        return fResult;
    }
}

#endif
