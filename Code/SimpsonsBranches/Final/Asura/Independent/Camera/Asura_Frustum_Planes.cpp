// Frustum planes: each a normal and a position along it. Start invalid.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Frustum_Planes.h"
#include "Asura_AVector3.h"
#include "Asura_Platform_MemoryManagement.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Frustum_Planes::Asura_Frustum_Planes(const int iCount)
{
    m_bInvalid = true;
    m_iCount = iCount;
    m_afPosition = new float[iCount];
    m_axNormal = new Asura_AVector3[iCount];
}

Asura_Frustum_Planes::~Asura_Frustum_Planes()
{
    if (m_afPosition) {
        delete[] m_afPosition;
        m_afPosition = 0;
    }
    if (m_axNormal) {
        delete[] m_axNormal;
        m_axNormal = 0;
    }
    m_iCount = 0;
    m_bInvalid = true;
}
