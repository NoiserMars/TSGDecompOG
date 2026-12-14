// Client start point: client-side position and orientation, switched on / off by messages 3 and 4. Versions 1+ carry
// two server-entity words that the client skips.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_StartPoint.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ClientEntity_StartPoint>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ClientEntity_StartPoint> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ClientEntity_StartPoint>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ClientEntity_StartPoint> Asura_ClientEntity_StartPoint::s_xList;

Asura_ClientEntity_StartPoint::~Asura_ClientEntity_StartPoint()
{
    s_xList.RemoveFromList(this);
}

void Asura_ClientEntity_StartPoint::Create(unsigned int uGuid, Asura_Chunk_Stream &xStream)
{
    Asura_ClientEntity_StartPoint *pxStartPoint = new Asura_ClientEntity_StartPoint(uGuid);
    if (pxStartPoint)
        pxStartPoint->ReadFromChunkStream(xStream);
}

void Asura_ClientEntity_StartPoint::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iChunkVersion = -1;
    xStream >> iChunkVersion;
    if (iChunkVersion >= 1) {
        int iEntityServer_Version;
        int iEntityServer_NumEvents;
        xStream >> iEntityServer_Version;
        xStream >> iEntityServer_NumEvents;
    }
    switch (iChunkVersion) {
    case 0:
    case 1:
        xStream >> m_xPosition;
        xStream >> m_xOrientation;
        xStream >> m_uStartPointFlags;
        break;
    }
}

bool Asura_ClientEntity_StartPoint::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_ACTIVATE:
        m_bActive = true;
        return true;
    case ASURA_MSG_DEACTIVATE:
        m_bActive = false;
        return true;
    }
    return false;
}
