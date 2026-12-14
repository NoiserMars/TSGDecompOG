#ifndef ASURA_EULER_3_FROMMATRIX_H
#define ASURA_EULER_3_FROMMATRIX_H

// Asura_Euler_3::FromMatrix, Euler angles of a rotation matrix.
// NOTE: own header because it needs Asura_Maths_Scalar.h, whose file statics would otherwise be picked up by the
// other users of Asura_StreamValueViews.h.
#include "Asura_StreamValueViews.h"
#include "Asura_Maths_Scalar.h"

// At the poles (sine of x at +-1) x is +-pi/2, y takes the remaining heading, z is 0.
inline void Asura_Euler_3::FromMatrix(const Asura_Matrix_3x3 &m)
{
    float sx = -m.e23;

    if (sx < 1.0f)
    {
        if (sx > -1.0f)
        {
            x = Asura_Maths::ArcSine(sx);
            y = Asura_Maths::ArcTangent(m.e13, m.e33);
            z = Asura_Maths::ArcTangent(m.e21, m.e22);
        }
        else
        {
            x = -1.57079632679f;
            y = Asura_Maths::ArcTangent(-m.e31, m.e11);
            z = 0.0f;
        }
    }
    else
    {
        x = 1.57079632679f;
        y = Asura_Maths::ArcTangent(m.e12, m.e32);
        z = 0.0f;
    }
}

#endif
