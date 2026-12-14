#ifndef ASURA_MATHS_TRIG_H
#define ASURA_MATHS_TRIG_H

// Platform maths sine and cosine.
// NOTE: separate from Asura_Maths_Scalar.h (these are inline) so only the files that use them include them.
#include "MSL_math.h"

namespace Asura_Maths {
    static inline float Sine(float fAngle)
    {
        return (float)sin(fAngle);
    }
    static inline float Cosine(float fAngle)
    {
        return (float)cos(fAngle);
    }
}

#endif
