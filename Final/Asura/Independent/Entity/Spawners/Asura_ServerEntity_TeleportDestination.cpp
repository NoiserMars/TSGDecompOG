// Teleport destination: a saved position and orientation, found by guid through the list.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_TeleportDestination.h"
#include "Asura_Chunk_Stream.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_TeleportDestination>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_TeleportDestination> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_TeleportDestination>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerEntity_TeleportDestination> Asura_ServerEntity_TeleportDestination::s_xList;

Asura_ServerEntity_TeleportDestination::~Asura_ServerEntity_TeleportDestination()
{
    s_xList.RemoveFromList(this);
}

Asura_ServerEntity_TeleportDestination *Asura_ServerEntity_TeleportDestination::Create(const unsigned int uGuid)
{
    return new Asura_ServerEntity_TeleportDestination(uGuid);
}

void Asura_ServerEntity_TeleportDestination::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion = 1;
    xStream >> uVersion;
    if (uVersion == 0) {
        xStream >> m_xPosition;
        xStream >> m_xOrientation;
    }
}

void Asura_ServerEntity_TeleportDestination::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0u;
    xStream << m_xPosition;
    xStream << m_xOrientation;
}
