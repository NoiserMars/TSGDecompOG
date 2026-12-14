// Entity-relative attractor; nodes are stored relative to a parent entity and follow it.
#include "Asura_Chunk_Attractors.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Attractor_EntityViews.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#include "Asura_Platform_MemoryManagement.h"
inline Asura_Attractor_Data::~Asura_Attractor_Data() {}
inline Asura_Attractor_Compiled::~Asura_Attractor_Compiled() {}
inline Asura_Attractor_EntityRelative::~Asura_Attractor_EntityRelative() {}
inline void Asura_Attractor_Compiled::GetNormal(Asura_Vector_3 &normal) const
{
    normal = m_xNormal;
}

// Starts with no position worked out for any frame.
Asura_Attractor_EntityRelative::Asura_Attractor_EntityRelative()
{
    m_uFrameStamp = ~0u;
    m_bPositionValid = false;
}

#include "Asura_Timers.h"

// Moves the nodes with the parent entity once per frame (server or client). Returns false if the parent isn't found.
bool Asura_Attractor_EntityRelative::UpdatePosition()
{
    unsigned int frame = Asura_Timers::GetFrameNumber();
    if (frame == m_uFrameStamp) return m_bPositionValid;
    m_bPositionValid = false;
    m_uFrameStamp = frame;
    if (Asura_Network::s_pfnProject_ServerMessageHandler) {
        Asura_ServerEntity_PhysicalObject *parent = Asura_ServerEntity_PhysicalObject::FindEntity(m_uParentGuid);
        if (parent) {
            m_axNodes[0].m_xPosition = m_axRelativePosition[0] * *parent->GetOrientation()
                + *parent->GetPosition();
            m_axNodes[1].m_xPosition = m_axRelativePosition[1] * *parent->GetOrientation()
                + *parent->GetPosition();
            m_bPositionValid = true;
        }
    } else if (Asura_Network::s_pfnProject_ClientMessageHandler) {
        Asura_ClientEntity_PhysicalObject *parent = FindAttractorParent(
            Asura_ClientEntity_PhysicalObject::s_xList, m_uParentGuid);
        if (parent) {
            m_axNodes[0].m_xPosition = m_axRelativePosition[0] * *parent->GetCurrentOrientation()
                + *parent->GetCurrentPosition();
            m_axNodes[1].m_xPosition = m_axRelativePosition[1] * *parent->GetCurrentOrientation()
                + *parent->GetCurrentPosition();
            m_bPositionValid = true;
        }
    }
    return m_bPositionValid;
}

// The normal, turned by the parent's orientation.
void Asura_Attractor_EntityRelative::GetNormal(Asura_Vector_3 &xNormal) const
{
    Asura_Attractor_Compiled::GetNormal(xNormal);
    if (Asura_Network::s_pfnProject_ServerMessageHandler) {
        Asura_ServerEntity_PhysicalObject *parent = Asura_ServerEntity_PhysicalObject::FindEntity(m_uParentGuid);
        if (parent) xNormal = RotateAttractorVector(xNormal, *parent->GetOrientation());
    } else if (Asura_Network::s_pfnProject_ClientMessageHandler) {
        Asura_ClientEntity_PhysicalObject *parent = FindAttractorParent(
            Asura_ClientEntity_PhysicalObject::s_xList, m_uParentGuid);
        if (parent) xNormal = RotateAttractorVector(xNormal, *parent->GetCurrentOrientation());
    }
}
