// Server actor. Only the game's own actors are used, so the linker strips this file's code. The actor list survives,
// along with the physical object's small default methods and its type info, since the other server entities share them.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_Actor.h"
#include "Asura_Physics_Object.h"
#include "Asura_Maths.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Impulse and velocity come from the physics object; zero without one.
inline Asura_Vector_3 *Asura_ServerEntity_PhysicalObject::GetImpulse() const
{
    if (m_pxDynamicObject == 0)
        return &Asura_Maths::ZeroVector3;
    return (Asura_Vector_3 *)&m_pxDynamicObject->GetLinImpulse();
}

inline void Asura_ServerEntity_PhysicalObject::SetLinImpulse(const Asura_Vector_3 &xImpulse)
{
    if (m_pxDynamicObject)
        m_pxDynamicObject->ApplyImpulse(xImpulse, true);
}

inline Asura_Vector_3 *Asura_ServerEntity_PhysicalObject::GetVelocity() const
{
    if (m_pxDynamicObject == 0)
        return &Asura_Maths::ZeroVector3;
    return (Asura_Vector_3 *)&m_pxDynamicObject->GetLinImpulse();
}

inline void Asura_ServerEntity_PhysicalObject::SetLinVelocity(const Asura_Vector_3 &xVelocity)
{
    if (m_pxDynamicObject)
        m_pxDynamicObject->SetLinVelocity(xVelocity);
}

inline void Asura_ServerEntity_PhysicalObject::SetPosition(const Asura_Vector_3 &xPosition)
{
    if (m_pxDynamicObject)
        m_pxDynamicObject->SetPosition(xPosition);
}

inline void Asura_ServerEntity_PhysicalObject::SetOrientation(const Asura_Matrix_3x3 &xOrientation)
{
    if (m_pxDynamicObject)
        m_pxDynamicObject->SetOrientation(xOrientation);
}

// A physical object can always be saved, and by default ignores cutscene hiding and forced updates.
inline bool Asura_ServerEntity_PhysicalObject::CanBeSavedToChunk() const { return true; }
inline void Asura_ServerEntity_PhysicalObject::ForceUpdateMessage() {}
inline void Asura_ServerEntity_PhysicalObject::HandleHideForCutscene(bool bHide) {}

template <> inline Asura_Hashed_List<Asura_ServerEntity_Actor>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_Actor> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_Actor>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerEntity_Actor> Asura_ServerEntity_Actor::s_xList;

void Asura_ServerEntity_Actor::Update()
{
    Asura_ServerEntity_PhysicalObject::Update();
}

bool Asura_ServerEntity_Actor::HandleMessage(const Asura_Message *pxMessage)
{
    return Asura_ServerEntity_PhysicalObject::HandleMessage(pxMessage);
}

void Asura_ServerEntity_Actor::FillInChunkBuffer(char *&pcChunkBfr)
{
    Asura_ServerEntity_PhysicalObject::FillInChunkBuffer(pcChunkBfr);
}

int Asura_ServerEntity_Actor::GetChunkBufferSize()
{
    return Asura_ServerEntity_PhysicalObject::GetChunkBufferSize();
}

void Asura_ServerEntity_Actor::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_ServerEntity_PhysicalObject::InitialiseFromChunkBuffer(pcChunkBfr);
}
