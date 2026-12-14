// Server glass pane. TSG has no glass, so the linker removes the file's code; only the panes' list and the physics
// object's ReadFromChunkStream entries for the pane's vtable survive.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_Glass.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_Glass>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_Glass> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_Glass>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerEntity_Glass> Asura_ServerEntity_Glass::s_xList;

void Asura_ServerEntity_Glass::FillInChunkBuffer(char *&pcChunkBfr)
{
    Asura_ServerEntity_PhysicsObject::FillInChunkBuffer(pcChunkBfr);
}

int Asura_ServerEntity_Glass::GetChunkBufferSize()
{
    return Asura_ServerEntity_PhysicsObject::GetChunkBufferSize();
}

bool Asura_ServerEntity_Glass::HandleMessage(const Asura_Message *pxMessage)
{
    return Asura_ServerEntity_PhysicsObject::HandleMessage(pxMessage);
}

void Asura_ServerEntity_Glass::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_ServerEntity_PhysicsObject::InitialiseFromChunkBuffer(pcChunkBfr);
}

void Asura_ServerEntity_Glass::MakeDead()
{
    Asura_ServerEntity_PhysicsObject::MakeDead();
}

void Asura_ServerEntity_Glass::Update()
{
    Asura_ServerEntity_PhysicsObject::Update();
}

void Asura_ServerEntity_Glass::MakeClientUpdateMessage()
{
    Asura_ServerEntity_PhysicsObject::MakeClientUpdateMessage();
}
