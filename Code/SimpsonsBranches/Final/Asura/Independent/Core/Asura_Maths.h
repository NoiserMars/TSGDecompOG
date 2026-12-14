#ifndef ASURA_MATHS_H
#define ASURA_MATHS_H

// Engine maths namespace. Shared constants (zero vectors, identity rotations / matrices), ray tests, nearest
// points, small scalar helpers (Min, Max, ClampToRange, angle conversions).
// NOTE: don't include this header in the same file as Simp_CoreCombinedUpdateViews.h, which has its own copies of
// Min and Max.
#include "MSL_math.h"
class Asura_Euler_3;
class Asura_Vector_3;
class Asura_Matrix_3x3;
class Asura_AVector3;
class Asura_Bounding_Box;
class Asura_Quat;
class Asura_IntVector_2;
class Asura_Vector_2;
class Asura_AVector4;
class Asura_AMatrix3x3;
class Asura_AMatrix4x4;
namespace Asura_Maths {
    extern Asura_Quat IdentityQuat;
    extern Asura_Euler_3 ZeroEuler3;
    extern Asura_Vector_3 ZeroVector3;
    extern Asura_Vector_2 ZeroVector2;
    extern Asura_Matrix_3x3 IdentityMatrix3x3;
    extern Asura_IntVector_2 ZeroIntVector2;
    extern Asura_AVector3 ZeroAVector3;
    extern Asura_AVector4 ZeroAVector4W0;
    extern Asura_AVector4 ZeroAVector4W1;
    extern Asura_AMatrix3x3 IdentityAMatrix3x3;
    extern Asura_AMatrix4x4 IdentityAMatrix4x4;
    void GetNearestPointOnLineSegment(const Asura_AVector3 &xLineStart, const Asura_AVector3 &xLineEnd,
                                      const Asura_AVector3 &xPoint, Asura_AVector3 &xNearestPoint);
    void OrientationFromDirection(Asura_Matrix_3x3 &Orientation, const Asura_Vector_3 &xDirection);
    // Ray tests from alpha to beta.
    bool RayIntersectsSphere(const Asura_Vector_3 &alpha, const Asura_Vector_3 &beta, const Asura_Vector_3 &centre,
                             float radius, float *pfFirstIntersectDist, bool bTreatAsHollow);
    float RayIntersectsTri(const Asura_Vector_3 &alpha, const Asura_Vector_3 &beta, const Asura_Vector_3 &v0,
                           const Asura_Vector_3 &v1, const Asura_Vector_3 &v2, bool &facingToward);
    float RayIntersectsTri(const Asura_AVector3 &alpha, const Asura_AVector3 &beta, const Asura_AVector3 &v0,
                           const Asura_AVector3 &v1, const Asura_AVector3 &v2, bool &facingToward);
    bool RayIntersectsBoundingBox(const Asura_Vector_3 &xAlpha, const Asura_Vector_3 &xBeta,
                                  const Asura_Bounding_Box &xBox, float *pfDistance, Asura_Vector_3 *pxHitPosition,
                                  bool *pbInside, Asura_Vector_3 *pxNormal);
    static float DegToRad(float fDegrees) { return (3.14159265f / 180.0f) * fDegrees; }
    // Wraps an angle into -pi .. pi.
    static inline float RadiansToZeroCentredRange(float fRadians)
    {
        float fTwoPi = 6.2831855f;
        fRadians = (float)fmod(fRadians, fTwoPi);
        if (fRadians < -3.1415927f) fRadians += fTwoPi;
        else if (fRadians >= 3.1415927f) fRadians -= fTwoPi;
        return fRadians;
    }
    // Wraps an angle into 0 .. 2pi.
    static inline float RadiansToZeroMinimumRange(float fRadians)
    {
        float fTwoPi = 6.2831855f;
        fRadians = (float)fmod(fRadians, fTwoPi);
        if (fRadians < 0.0f) fRadians += fTwoPi;
        else if (fRadians >= 6.2831855f) fRadians -= fTwoPi;
        return fRadians;
    }
    static inline float Max(float a, float b) { return a > b ? a : b; }
    static inline float Min(float a, float b) { return a < b ? a : b; }
    template<class T> static inline T ClampToRange(const T &xValue, const T &xMinimum, const T &xMaximum)
    {
        if (xValue < xMinimum) return xMinimum;
        if (xValue > xMaximum) return xMaximum;
        return xValue;
    }
}

#endif
