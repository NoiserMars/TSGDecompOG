// Fragment generation: the fragment shape hash of a destroyed shape, and a fragment type's fragments thrown out of a
// bounding box in random directions.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Fragment_System.h"
#include "Asura_Shape_Instance.h"
#include "Asura_Shape.h"
#include "Asura_Shape_System.h"
#include "Asura_CollisionMesh.h"
#include "Asura_Entity_Fragment.h"
#include "Asura_Random.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_PlatformSqrt.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// A random vector inside the unit sphere (rejecting the centre), normalised with the platform square root.
static inline void RandomUnitVector(Asura_Vector_3 &xVector)
{
    float fLengthSquared;
    do {
        xVector.x = Asura_Random::GetFloat(-1.0f, 1.0f);
        xVector.y = Asura_Random::GetFloat(-1.0f, 1.0f);
        xVector.z = Asura_Random::GetFloat(-1.0f, 1.0f);
        fLengthSquared = xVector.x * xVector.x + xVector.y * xVector.y + xVector.z * xVector.z;
    } while (fLengthSquared > 1.0f || fLengthSquared < 0.01f);
    float fLength = AsuraPlatformSqrt(fLengthSquared);
    float fInverse = 1.0f / fLength;
    xVector.x *= fInverse;
    xVector.y *= fInverse;
    xVector.z *= fInverse;
}

unsigned int Asura_Fragment_System::GetDestroyedShapeHash(unsigned int uFragmentHash)
{
    Asura_FragmentType *pxFragmentType = GetFragmentType(uFragmentHash);
    if (!pxFragmentType)
        return 0;
    return pxFragmentType->GetDestroyedShapeHash();
}

void Asura_Fragment_System::GenerateFragments(const Asura_Shape_Instance *pxShapeInstance, const Asura_Vector_3 *pxVelocity,
                                              float fEnergy)
{
    const Asura_Vector_3 &xPosition = pxShapeInstance->m_xPos;
    const Asura_Matrix_3x3 &xOrient = pxShapeInstance->m_xOri;
    if (pxShapeInstance->m_uShapeHashID) {
        Asura_Shape *pxShape =
            Asura_Shape_System::s_xHandler.m_xShapeTree.GetDataByHash(pxShapeInstance->m_uShapeHashID, true);
        if (pxShape) {
            unsigned int uFragmentHash = pxShape->m_uFragmentHashID;
            const Asura_Bounding_Box *pxBoundingBox = 0;
            if (pxShape->m_pxLOSCollisionData)
                pxBoundingBox = &pxShape->m_pxLOSCollisionData->m_xBoundingBox;
            Asura_FragmentType *pxFragmentType = GetFragmentType(uFragmentHash);
            if (pxFragmentType)
                pxFragmentType->GenerateFragments(xPosition, xOrient, pxBoundingBox, pxVelocity, fEnergy);
        }
    }
}

void Asura_FragmentType::GenerateFragments(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient,
                                           const Asura_Bounding_Box *pxBoundingBox, const Asura_Vector_3 *pxVelocity,
                                           float fEnergy)
{
    if (m_bAnimatedFragment) {
        Asura_Entity_AnimatedFragment::Project_Create(m_uFragmentHash, m_uFragmentHash, xPosition, xOrient);
        return;
    }
    for (int i = 0; i < m_iNumberOfFragments; i++) {
        Asura_Fragment *pxFragment = &m_pxFragments[i];
        if (pxFragment->m_uFlags & 2)
            continue;
        for (int j = 0; j < pxFragment->m_iQuantity; j++) {
            Asura_Vector_3 xFragPosition;
            Asura_Vector_3 xFragVelocity;
            if (pxFragment->m_uFlags & 1) {
                xFragPosition = pxFragment->m_xPosition;
            } else if (pxBoundingBox) {
                xFragPosition.x = Asura_Random::GetFloat(pxBoundingBox->MinX, pxBoundingBox->MaxX);
                xFragPosition.y = Asura_Random::GetFloat(pxBoundingBox->MinY, pxBoundingBox->MaxY);
                xFragPosition.z = Asura_Random::GetFloat(pxBoundingBox->MinZ, pxBoundingBox->MaxZ);
            } else {
                xFragPosition.x = Asura_Random::GetFloat(-0.2f, 0.2f);
                xFragPosition.y = Asura_Random::GetFloat(-0.2f, 0.2f);
                xFragPosition.z = Asura_Random::GetFloat(-0.2f, 0.2f);
            }
            if (pxVelocity) {
                xFragVelocity = *pxVelocity;
                Asura_Vector_3 xRandomVector;
                RandomUnitVector(xRandomVector);
                xFragVelocity += xRandomVector * fEnergy;
            } else {
                xFragVelocity = xFragPosition;
                if (xFragVelocity.x == 0.0f && xFragVelocity.y == 0.0f && xFragVelocity.z == 0.0f)
                    xFragVelocity.y = -1.0f;
                else
                    xFragVelocity.Normalise();
                xFragVelocity.x += Asura_Random::GetFloat(-0.3f, 0.3f);
                xFragVelocity.y += Asura_Random::GetFloat(-0.3f, 0.3f);
                xFragVelocity.z += Asura_Random::GetFloat(-0.3f, 0.3f);
                xFragVelocity *= 2.0f * fEnergy;
                xFragVelocity = xFragVelocity * xOrient;
            }
            xFragPosition = xFragPosition * xOrient + xPosition;
            Asura_Entity_Fragment::Project_Create(pxFragment->m_uShapeHash, xFragPosition, xOrient, xFragVelocity);
        }
    }
}
