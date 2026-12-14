// Collision object: an oriented box with a bounding sphere. LOS tests try the sphere, then the box in its own space;
// FillPolyArray emits the box as twelve triangles. Collision box = collision object built from six extents or a
// bounding box.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Collision_Object.h"
#include "Asura_Collision_Box.h"
#include "Asura_Collision_Poly.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_LOS.h"
#include "Asura_Maths.h"
#include "RVL_Mtx.h"

// File's memory-management static.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Collision_Object::Asura_Collision_Object()
{
    m_fBoundingRadius = 0.0f;
    m_usOverallFlags = 0;
    m_sOverallMaterial = -1;
    m_uOverallMaterialResponse = 0;
}

// A flat box gets a small thickness on each flat axis.
void Asura_Collision_Object::ResetBB()
{
    if (m_xBoundingBox.MinX == m_xBoundingBox.MaxX)
        m_xBoundingBox.MaxX += 0.001f;
    if (m_xBoundingBox.MinY == m_xBoundingBox.MaxY)
        m_xBoundingBox.MaxY += 0.001f;
    if (m_xBoundingBox.MinZ == m_xBoundingBox.MaxZ)
        m_xBoundingBox.MaxZ += 0.001f;
}

// Writes up to iMaxNumber triangles of the (optionally rotated) box at xPosition; returns the count written.
int Asura_Collision_Object::FillPolyArray(int iMaxNumber, Asura_Collision_Poly *&pxPolyPtr, const Asura_Vector_3 &xPosition,
                                          const Asura_Matrix_3x3 *pxOrient) const
{
    static int s_iaTriIndex[12][3] = {
        {0, 4, 5}, {1, 0, 5}, {4, 6, 7}, {5, 4, 7}, {0, 2, 6}, {4, 0, 6},
        {3, 7, 6}, {2, 3, 6}, {0, 1, 3}, {2, 0, 3}, {1, 5, 7}, {3, 1, 7}
    };
    if (iMaxNumber <= 0)
        return 0;
    if (!pxPolyPtr)
        return 0;
    Asura_Vector_3 xCorner[8];
    Asura_Vector_3 *pxCorner = xCorner;
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            for (int k = 0; k < 2; k++) {
                pxCorner->x = i ? m_xBoundingBox.MaxX : m_xBoundingBox.MinX;
                pxCorner->y = j ? m_xBoundingBox.MaxY : m_xBoundingBox.MinY;
                pxCorner->z = k ? m_xBoundingBox.MaxZ : m_xBoundingBox.MinZ;
                if (pxOrient)
                    *pxCorner = *pxCorner * *pxOrient;
                *pxCorner += xPosition;
                pxCorner++;
            }
        }
    }
    int iNumberAdded = 0;
    for (int i = 0; i < 12; i++) {
        if (iMaxNumber == iNumberAdded)
            break;
        pxPolyPtr->Vertex[0] = xCorner[s_iaTriIndex[i][0]];
        pxPolyPtr->Vertex[1] = xCorner[s_iaTriIndex[i][1]];
        pxPolyPtr->Vertex[2] = xCorner[s_iaTriIndex[i][2]];
        pxPolyPtr->Normal = (pxPolyPtr->Vertex[1] - pxPolyPtr->Vertex[0]) ^ (pxPolyPtr->Vertex[2] - pxPolyPtr->Vertex[0]);
        pxPolyPtr->Normal.Normalise();
        pxPolyPtr++;
        iNumberAdded++;
    }
    return iNumberAdded;
}

// Ray vs bounding sphere, then vs the box in its own space.
bool Asura_Collision_Object::LOSTestRotatedBB(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient,
                                              const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput) const
{
    if (pxInput->m_uPolyFlagsToIgnore & m_usOverallFlags)
        return false;
    float fDistance;
    Asura_Vector_3 xCentre = xPosition + m_xBoundingBox.CalculateCentre() * xOrient;
    if (Asura_Maths::RayIntersectsSphere(pxInput->m_xOrigin, pxInput->m_xDirection, xCentre, m_fBoundingRadius,
                                         &fDistance, false) &&
        fDistance < pxOutput->m_fDistanceToIntersection) {
    Asura_Vector_3 xAlpha = pxInput->m_xOrigin;
    Asura_Vector_3 xBeta = pxInput->m_xDirection;
    xAlpha -= xPosition;
    Asura_Matrix_3x3 xMat = xOrient;
    xMat.Transpose();
    xAlpha = xAlpha * xMat;
    xBeta = xBeta * xMat;
    Asura_Vector_3 xNormal;
    bool bStartedInside;
    if (Asura_Maths::RayIntersectsBoundingBox(xAlpha, xBeta, m_xBoundingBox, &fDistance, 0, &bStartedInside, &xNormal) &&
        fDistance < pxOutput->m_fDistanceToIntersection) {
        pxOutput->m_fDistanceToIntersection = fDistance;
        pxOutput->m_iHitBoneID = -1;
        pxOutput->m_iHitAttachmentID = -1;
        pxOutput->m_usPolyFlags = m_usOverallFlags;
        pxOutput->m_sMaterialID = m_sOverallMaterial;
        pxOutput->m_bStartedInside = bStartedInside;
        pxOutput->m_xNormal = xNormal * xOrient;
        return true;
    }
    }
    return false;
}

// Ray vs bounding sphere only.
bool Asura_Collision_Object::LOSTestSphere(const Asura_Vector_3 &xPosition, const Asura_LOS_InputData *pxInput,
                                           Asura_LOS_OutputData *pxOutput) const
{
    if (pxInput->m_uPolyFlagsToIgnore & m_usOverallFlags)
        return false;
    float fDistance;
    Asura_Vector_3 xCentre = xPosition + m_xBoundingBox.CalculateCentre();
    if (Asura_Maths::RayIntersectsSphere(pxInput->m_xOrigin, pxInput->m_xDirection, xCentre, m_fBoundingRadius,
                                         &fDistance, false) &&
        fDistance < pxOutput->m_fDistanceToIntersection) {
        Asura_Vector_3 xSphereHitPosition = pxInput->m_xOrigin + pxInput->m_xDirection * fDistance;
        pxOutput->m_fDistanceToIntersection = fDistance;
        pxOutput->m_iHitBoneID = -1;
        pxOutput->m_iHitAttachmentID = -1;
        pxOutput->m_usPolyFlags = m_usOverallFlags;
        pxOutput->m_sMaterialID = m_sOverallMaterial;
        pxOutput->m_xNormal = xSphereHitPosition - xCentre;
        pxOutput->m_xNormal.Normalise();
        return true;
    }
    return false;
}

inline void Asura_Collision_Box::CalculateRadius()
{
    Asura_Vector_3 xCentre = m_xBoundingBox.CalculateCentre();
    Asura_Vector_3 xRadius(m_xBoundingBox.MaxX, m_xBoundingBox.MaxY, m_xBoundingBox.MaxZ);
    xRadius -= xCentre;
    m_fBoundingRadius = PSVECMag((const Vec *)&xRadius);
}

Asura_Collision_Box::Asura_Collision_Box(float fMinX, float fMaxX, float fMinY, float fMaxY, float fMinZ, float fMaxZ)
{
    m_xBoundingBox.MinX = fMinX;
    m_xBoundingBox.MaxX = fMaxX;
    m_xBoundingBox.MinY = fMinY;
    m_xBoundingBox.MaxY = fMaxY;
    m_xBoundingBox.MinZ = fMinZ;
    m_xBoundingBox.MaxZ = fMaxZ;
    ResetBB();
    CalculateRadius();
}

Asura_Collision_Box::Asura_Collision_Box(const Asura_Bounding_Box &xBB)
{
    m_xBoundingBox = xBB;
    ResetBB();
    CalculateRadius();
}

void Asura_Collision_Box::ChangeBB(const Asura_Bounding_Box &xBB)
{
    m_xBoundingBox = xBB;
    ResetBB();
    CalculateRadius();
}
