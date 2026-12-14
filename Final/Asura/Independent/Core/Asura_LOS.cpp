// LOS tests: rays against spheres, triangles and bounding boxes; LOS against everything, the environment or the
// entities, with the shared output data.
#include "Asura_MemoryManagement_System.h"
#include "Asura_LOS.h"
#include "Asura_Maths.h"
#include "Asura_AVector3.h"
#include "Asura_Bounding_Box.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_Entity_System.h"
#include "Asura_Physics_Zone.h"
#include "RVL_Mtx.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline void Asura_LOS_OutputData::Reset(float fMaximumRange)
{
    m_fDistanceToIntersection = fMaximumRange;
    m_uHitEntity = 0;
    m_iHitBoneID = -1;
    m_iHitAttachmentID = -1;
    m_usPolyFlags = 0;
    m_xNormal = Asura_Maths::ZeroVector3;
    m_bHitEnvironment = false;
    m_bStartedInside = false;
    m_sMaterialID = -1;
}

Asura_LOS_OutputData Asura_LOS::s_xData;
unsigned int Asura_LOS::s_uLOSTestCount;
unsigned int Asura_LOS::s_uPolyFlagsToIgnore;
unsigned int Asura_LOS::s_uPolyFlagsToTestFor = 0xffffffff;

bool Asura_Maths::RayIntersectsSphere(const Asura_Vector_3 &alpha, const Asura_Vector_3 &beta, const Asura_Vector_3 &centre,
                                      float radius, float *pfFirstIntersectDist, bool bTreatAsHollow)
{
    Asura_Vector_3 l = centre - alpha;
    float d = PSVECDotProduct((const Vec *)&l, (const Vec *)&beta);
    float lsquared = PSVECDotProduct((const Vec *)&l, (const Vec *)&l);
    float rsquared = radius * radius;
    if (d < 0.0f && lsquared > rsquared)
        return false;
    float msquared = lsquared - d * d;
    if (msquared > rsquared)
        return false;
    if (!pfFirstIntersectDist)
        return true;
    float q = AsuraPlatformSqrt(rsquared - msquared);
    if (lsquared > rsquared)
        *pfFirstIntersectDist = d - q;
    else
        *pfFirstIntersectDist = bTreatAsHollow ? d + q : 0.0f;
    return true;
}

float Asura_Maths::RayIntersectsTri(const Asura_Vector_3 &alpha, const Asura_Vector_3 &beta, const Asura_Vector_3 &v0,
                                   const Asura_Vector_3 &v1, const Asura_Vector_3 &v2, bool &facingToward)
{
    Asura_Vector_3 e1 = v1 - v0;
    Asura_Vector_3 e2 = v2 - v0;
    Asura_Vector_3 p = beta ^ e2;
    float a = PSVECDotProduct((const Vec *)&e1, (const Vec *)&p);
    if (a > -1e-7f && a < 1e-7f)
        return 1e30f;
    a = 1.0f / a;
    Asura_Vector_3 s = alpha - v0;
    float u = a * PSVECDotProduct((const Vec *)&s, (const Vec *)&p);
    if (u < 0.0f || u > 1.0f)
        return 1e30f;
    Asura_Vector_3 q = s ^ e1;
    float v = a * PSVECDotProduct((const Vec *)&beta, (const Vec *)&q);
    if (v < 0.0f || u + v > 1.0f)
        return 1e30f;
    float lambda = a * PSVECDotProduct((const Vec *)&e2, (const Vec *)&q);
    if (a < 0.0f)
        facingToward = false;
    else
        facingToward = true;
    return lambda;
}

float Asura_Maths::RayIntersectsTri(const Asura_AVector3 &alpha, const Asura_AVector3 &beta, const Asura_AVector3 &v0,
                                   const Asura_AVector3 &v1, const Asura_AVector3 &v2, bool &facingToward)
{
    Asura_AVector3 e1 = v1 - v0;
    Asura_AVector3 e2 = v2 - v0;
    Asura_AVector3 p = beta ^ e2;
    float a = e1 * p;
    if (a > -1e-7f && a < 1e-7f)
        return 1e30f;
    a = 1.0f / a;
    Asura_AVector3 s = alpha - v0;
    float u = a * (s * p);
    if (u < 0.0f || u > 1.0f)
        return 1e30f;
    Asura_AVector3 q = s ^ e1;
    float v = a * (beta * q);
    if (v < 0.0f || u + v > 1.0f)
        return 1e30f;
    float lambda = a * (e2 * q);
    if (a < 0.0f)
        facingToward = false;
    else
        facingToward = true;
    return lambda;
}

// NOTE: the box test indexes its vectors by an unsigned element index.

// True if the ray from xAlpha to xBeta hits the box.
bool Asura_Maths::RayIntersectsBoundingBox(const Asura_Vector_3 &xAlpha, const Asura_Vector_3 &xBeta,
                                           const Asura_Bounding_Box &xBox, float *pfDistance,
                                           Asura_Vector_3 *pxHitPosition, bool *pbInside, Asura_Vector_3 *pxNormal)
{
    bool bInside = true;
    Asura_Vector_3 xMinCorner = Asura_Vector_3(xBox.MinX, xBox.MinY, xBox.MinZ);
    Asura_Vector_3 xMaxCorner = Asura_Vector_3(xBox.MaxX, xBox.MaxY, xBox.MaxZ);
    Asura_Vector_3 xLambda(-1.0f, -1.0f, -1.0f);
    Asura_Vector_3 xIntersection;
    for (int i = 0; i < 3; i++) {
        if (xAlpha[i] < xMinCorner[i]) {
            bInside = false;
            if (xBeta[i] <= 1e-30f)
                return false;
            xIntersection[i] = xMinCorner[i];
            xLambda[i] = (xMinCorner[i] - xAlpha[i]) / xBeta[i];
        } else if (xAlpha[i] > xMaxCorner[i]) {
            bInside = false;
            if (xBeta[i] >= -1e-30f)
                return false;
            xIntersection[i] = xMaxCorner[i];
            xLambda[i] = (xMaxCorner[i] - xAlpha[i]) / xBeta[i];
        }
    }
    if (bInside) {
        if (pxHitPosition)
            *pxHitPosition = xAlpha;
        if (pfDistance)
            *pfDistance = 0.0f;
        if (pbInside)
            *pbInside = true;
        if (pxNormal)
            *pxNormal = -xBeta;
        return true;
    }
    int iPlane = 0;
    if (xLambda[1] > xLambda[iPlane])
        iPlane = 1;
    if (xLambda[2] > xLambda[iPlane])
        iPlane = 2;
    for (int i = 0; i < 3; i++) {
        if (i != iPlane) {
            xIntersection[i] = xAlpha[i] + xLambda[iPlane] * xBeta[i];
            if (xIntersection[i] < xMinCorner[i] || xIntersection[i] > xMaxCorner[i])
                return false;
        }
    }
    if (pxHitPosition)
        *pxHitPosition = xIntersection;
    if (pfDistance)
        *pfDistance = xLambda[iPlane];
    if (pbInside)
        *pbInside = false;
    if (pxNormal) {
        pxNormal->z = 0.0f;
        pxNormal->y = 0.0f;
        pxNormal->x = 0.0f;
        if (xBeta[iPlane] > 0.0f)
            (*pxNormal)[iPlane] = -1.0f;
        else
            (*pxNormal)[iPlane] = 1.0f;
    }
    return true;
}

Asura_LOS_OutputData *Asura_LOS::TestAgainstEverything(const Asura_LOS_InputData *pxInputData)
{
    TestAgainstEnvironment(pxInputData);
    Asura_Entity_System::FindEntityInLOS(pxInputData, &s_xData);
    if (s_xData.m_uHitEntity)
        s_xData.m_bHitEnvironment = false;
    return &s_xData;
}

Asura_LOS_OutputData *Asura_LOS::TestAgainstEnvironment(const Asura_LOS_InputData *pxInputData)
{
    s_uLOSTestCount++;
    s_xData.Reset(pxInputData->m_fInitialMaximumRange);
    s_uPolyFlagsToIgnore = pxInputData->m_uPolyFlagsToIgnore;
    s_uPolyFlagsToTestFor = pxInputData->m_uPolyFlagsToTestFor;
    s_xData.m_bHitEnvironment = Asura_Physics_Environment::FindPolyInLOS(pxInputData, &s_xData);
    return &s_xData;
}

Asura_LOS_OutputData *Asura_LOS::TestAgainstEntities(const Asura_LOS_InputData *pxInputData)
{
    s_uLOSTestCount++;
    s_xData.Reset(pxInputData->m_fInitialMaximumRange);
    s_uPolyFlagsToIgnore = pxInputData->m_uPolyFlagsToIgnore;
    s_uPolyFlagsToTestFor = pxInputData->m_uPolyFlagsToTestFor;
    Asura_Entity_System::FindEntityInLOS(pxInputData, &s_xData);
    return &s_xData;
}

void Asura_LOS_InputData::Initialise(const Asura_Vector_3 &xOrigin, const Asura_Vector_3 &xDirection,
                                     const unsigned int uEntityToIgnore, const float fRange)
{
    m_xOrigin = xOrigin;
    m_xDirection = xDirection;
    m_uEntityToIgnore = uEntityToIgnore;
    m_fInitialMaximumRange = fRange;
    m_uFlags = 0;
    m_uPolyFlagsToIgnore = 8;
    m_uPolyFlagsToTestFor = 0xffffffff;
}

void Asura_LOS_InputData::Initialise(const Asura_Vector_3 &xOrigin, const Asura_Vector_3 &xDirection,
                                     const unsigned int uEntityToIgnore, const float fRange, const bool bBoundingBoxOnly)
{
    m_xOrigin = xOrigin;
    m_xDirection = xDirection;
    m_uEntityToIgnore = uEntityToIgnore;
    m_fInitialMaximumRange = fRange;
    m_uFlags = 0;
    m_bBoundingBoxOnly = bBoundingBoxOnly;
    m_uPolyFlagsToIgnore = 8;
    m_uPolyFlagsToTestFor = 0xffffffff;
}

void Asura_LOS_InputData::Initialise(const Asura_Vector_3 &xOrigin, const Asura_Vector_3 &xDirection,
                                     const unsigned int uEntityToIgnore, const float fRange, const bool bBoundingBoxOnly,
                                     const unsigned int uPolyFlagsToIgnore)
{
    m_xOrigin = xOrigin;
    m_xDirection = xDirection;
    m_uEntityToIgnore = uEntityToIgnore;
    m_fInitialMaximumRange = fRange;
    m_uFlags = 0;
    m_bBoundingBoxOnly = bBoundingBoxOnly;
    m_uPolyFlagsToIgnore = uPolyFlagsToIgnore;
    m_uPolyFlagsToTestFor = 0xffffffff;
}
