// Oriented volume: a box with an orientation. Identity orientation tests the box directly; otherwise the point is
// taken into the box's frame (relative to its centre, turned by the conjugate orientation) and the answer turned back.
#include "Asura_MemoryManagement_System.h"
#include "Asura_ClientEntity_CameraVolume.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_OrientedVolume::Contains(const Asura_Vector_3 &xPosition) const
{
    if (m_xOrient.w == 1.0f)
        return m_xBox.Contains(xPosition);
    Asura_Vector_3 xCentre = m_xBox.CalculateCentre();
    Asura_Vector_3 xRelative = xPosition - xCentre;
    Asura_Quat xOrientInverse = m_xOrient;
    xOrientInverse.x = -xOrientInverse.x;
    xOrientInverse.y = -xOrientInverse.y;
    xOrientInverse.z = -xOrientInverse.z;
    xOrientInverse.RotateVector(xRelative, xRelative);
    return m_xBox.Contains(xRelative + xCentre);
}

void Asura_OrientedVolume::CalcMinVectorIntoVolume(const Asura_Vector_3 &xPosition, Asura_Vector_3 &xVector) const
{
    if (m_xOrient.w == 1.0f) {
        m_xBox.CalcMinVectorIntoBox(xPosition, xVector);
        return;
    }
    Asura_Vector_3 xCentre = m_xBox.CalculateCentre();
    Asura_Vector_3 xRelative = xPosition - xCentre;
    Asura_Quat xOrientInverse = m_xOrient;
    xOrientInverse.x = -xOrientInverse.x;
    xOrientInverse.y = -xOrientInverse.y;
    xOrientInverse.z = -xOrientInverse.z;
    xOrientInverse.RotateVector(xRelative, xRelative);
    m_xBox.CalcMinVectorIntoBox(xRelative + xCentre, xVector);
    m_xOrient.RotateVector(xVector, xVector);
}
