#ifndef ASURA_QUAT_FROMMATRIX_H
#define ASURA_QUAT_FROMMATRIX_H

// Asura_Quat::FromMatrix.
// NOTE: own header, since its index table gets emitted into every file that sees the definition.
#include "Asura_StreamValueViews.h"
#include "Asura_PlatformSqrt.h"
// Quat from a rotation matrix. Uses the trace when positive, else the largest diagonal element.
inline void Asura_Quat::FromMatrix(const Asura_Matrix_3x3 &xMatrix)
{
    int nxt[3] = {1, 2, 0};

    float trace, s;

    trace = xMatrix.Element[0][0] + xMatrix.Element[1][1] + xMatrix.Element[2][2];

    if (trace > 0.0f)
    {
        s = AsuraPlatformSqrt(trace + 1.0f);
        w = s * 0.5f;
        s = 0.5f / s;

        x = (xMatrix.Element[2][1] - xMatrix.Element[1][2]) * s;
        y = (xMatrix.Element[0][2] - xMatrix.Element[2][0]) * s;
        z = (xMatrix.Element[1][0] - xMatrix.Element[0][1]) * s;
    }
    else
    {
        int i, j, k;
        float q[4];

        i = 0;
        if (xMatrix.Element[1][1] > xMatrix.Element[0][0]) i = 1;
        if (xMatrix.Element[2][2] > xMatrix.Element[i][i]) i = 2;
        j = nxt[i];
        k = nxt[j];

        s = AsuraPlatformSqrt((xMatrix.Element[i][i] - (xMatrix.Element[j][j] + xMatrix.Element[k][k])) + 1.0f);

        q[i] = s * 0.5f;
        s = 0.5f / s;
        q[3] = (xMatrix.Element[k][j] - xMatrix.Element[j][k]) * s;
        q[j] = (xMatrix.Element[j][i] + xMatrix.Element[i][j]) * s;
        q[k] = (xMatrix.Element[k][i] + xMatrix.Element[i][k]) * s;

        x = q[0];
        y = q[1];
        z = q[2];
        w = q[3];
    }
}

#endif
