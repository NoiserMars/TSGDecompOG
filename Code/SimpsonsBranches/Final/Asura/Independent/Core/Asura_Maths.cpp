// Engine maths: shared zero / identity constants, the two random generators, nearest point on a segment, approximate
// matrix compare, quaternion -> axis-angle, and the rotation taking one vector onto another.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_StreamValueViews.h"
#include "Asura_Quat_Slerp.h"
#include "Asura_AVector3.h"
#include "Asura_AVector4.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_AMatrix4x4.h"
#include "Asura_IntVector_2.h"
#include "Asura_Random.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_IntVector_2 Asura_Maths::ZeroIntVector2(0, 0);
Asura_Euler_3 Asura_Maths::ZeroEuler3(0.0f, 0.0f, 0.0f);
Asura_AVector3 Asura_Maths::ZeroAVector3(0.0f, 0.0f, 0.0f);
Asura_AVector4 Asura_Maths::ZeroAVector4W0(0.0f, 0.0f, 0.0f, 0.0f);
Asura_AVector4 Asura_Maths::ZeroAVector4W1(0.0f, 0.0f, 0.0f, 1.0f);
Asura_AMatrix3x3 Asura_Maths::IdentityAMatrix3x3(1.0f, 0.0f, 0.0f,
                                                 0.0f, 1.0f, 0.0f,
                                                 0.0f, 0.0f, 1.0f);
Asura_AMatrix4x4 Asura_Maths::IdentityAMatrix4x4(1.0f, 0.0f, 0.0f, 0.0f,
                                                 0.0f, 1.0f, 0.0f, 0.0f,
                                                 0.0f, 0.0f, 1.0f, 0.0f,
                                                 0.0f, 0.0f, 0.0f, 1.0f);
Asura_RandomGenerator Asura_Random::s_xSharedGenerator;
Asura_RandomGenerator Asura_Random::s_xSeededGenerator;

// Segment point nearest to xPoint.
void Asura_Maths::GetNearestPointOnLineSegment(const Asura_AVector3 &xLineStart, const Asura_AVector3 &xLineEnd,
                                               const Asura_AVector3 &xPoint, Asura_AVector3 &xNearestPoint)
{
    Asura_AVector3 xLine = xLineEnd - xLineStart;
    float fLineLengthSquared = xLine.MagnitudeSquared();

    float fLambda = 0.0f;
    if (fLineLengthSquared > 0.0f) {
        fLambda = ClampToRange(((xPoint - xLineStart) * xLine) / fLineLengthSquared, 0.0f, 1.0f);
    }

    xNearestPoint = xLineStart + xLine * fLambda;
}

// Clears both random generators.
void Asura_Random::Initialise()
{
    s_xSharedGenerator.m_xGenerator.m_iLow = 0;
    s_xSharedGenerator.m_xGenerator.m_iHigh = -1;
    s_xSeededGenerator.m_xGenerator.m_iLow = 0;
    s_xSeededGenerator.m_xGenerator.m_iHigh = -1;
}

// True if every element differs from xMat's by less than the tolerance.
// True if two values differ by less than the tolerance.
static inline bool ApproxEq(float fA, float fB, float fEpsilon)
{
    if (Asura_Maths::Abs(fB - fA) < fEpsilon)
        return true;
    return false;
}

bool Asura_Matrix_3x3::ApproximatelyEquals(const Asura_Matrix_3x3 &xMat, float fEpsilon) const
{
    return ApproxEq(xMat.e11, e11, fEpsilon) &&
           ApproxEq(xMat.e12, e12, fEpsilon) &&
           ApproxEq(xMat.e13, e13, fEpsilon) &&
           ApproxEq(xMat.e21, e21, fEpsilon) &&
           ApproxEq(xMat.e22, e22, fEpsilon) &&
           ApproxEq(xMat.e23, e23, fEpsilon) &&
           ApproxEq(xMat.e31, e31, fEpsilon) &&
           ApproxEq(xMat.e32, e32, fEpsilon) &&
           ApproxEq(xMat.e33, e33, fEpsilon);
}

// Rotation angle, axis in xAxis. Zero axis gives angle 0 about +Y.
float Asura_Quat::ToRotation(Asura_Vector_3 &xAxis) const
{
    xAxis.x = x;
    xAxis.y = y;
    xAxis.z = z;

    if (xAxis == Asura_Maths::ZeroVector3) {
        xAxis.y = 1.0f;
        return 0.0f;
    } else {
        float fSinHalfAngle = xAxis.Normalise();

        return 2.0f * Asura_Maths::ArcSine(fSinHalfAngle) * Asura_Maths::Sign(w);
    }
}

// Same for an aligned vector.
// NOTE: nothing calls this overload, so the build drops it.
float Asura_Quat::ToRotation(Asura_AVector3 &xAxis) const
{
    xAxis.m_fX = x;
    xAxis.m_fY = y;
    xAxis.m_fZ = z;

    if (xAxis == Asura_Maths::ZeroAVector3) {
        xAxis.m_fY = 1.0f;
        return 0.0f;
    } else {
        float fSinHalfAngle = xAxis.NormaliseReturningMagnitude();

        return 2.0f * Asura_Maths::ArcSine(fSinHalfAngle) * Asura_Maths::Sign(w);
    }
}

// Shortest rotation taking xA onto xB; opposite vectors get a half turn about a perpendicular axis.
void Asura_Quat::RotationFromAToB(const Asura_Vector_3 &xA, const Asura_Vector_3 &xB)
{
    float fDot = xA * xB;
    Asura_Vector_3 xAxis = xA ^ xB;

    if (fDot == -1.0f) {
        const float fY = xA.y;
        if (Asura_Maths::Abs(fY) > 0.999f) {
            x = -fY;
            y = 0.0f;
            z = 0.0f;
            w = 0.0f;
        } else {
            x = xA.z;
            y = 0.0f;
            z = -xA.x;
            w = 0.0f;
        }
    } else {
        Asura_Vector_3 xAxis = xA ^ xB;

        x = xAxis.x;
        y = xAxis.y;
        z = xAxis.z;
        w = 1.0f + fDot;
    }

    Normalise();
}

void Asura_Quat::RotationFromAToB(const Asura_AVector3 &xA, const Asura_AVector3 &xB)
{
    float fDot = xA * xB;

    if (fDot == -1.0f) {
        if (Asura_Maths::Abs(xA.m_fY) > 0.999f) {
            x = -xA.m_fY;
            y = 0.0f;
            z = 0.0f;
            w = 0.0f;
        } else {
            x = xA.m_fZ;
            y = 0.0f;
            z = -xA.m_fX;
            w = 0.0f;
        }
    } else {
        Asura_AVector3 xAxis = xA ^ xB;

        x = xAxis.m_fX;
        y = xAxis.m_fY;
        z = xAxis.m_fZ;
        w = 1.0f + fDot;
    }

    Normalise();
}
