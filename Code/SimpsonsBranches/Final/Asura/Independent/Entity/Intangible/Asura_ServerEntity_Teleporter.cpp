// Teleporter (classification 68). Messages 3 / 4 switch it on / off (via SetActive). While active, message 83 teleports
// the entity whose guid it carries, and message 5 sends message 137 to begin a player teleport to the first existing
// destination, with the fade settings if m_bPerformFade is set.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_Teleporter.h"
#include "Asura_ServerEntity_TeleportDestination.h"
#include "Asura_Teleport_Messages.h"
#include "Asura_Teleport_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_Teleporter>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_Teleporter> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_Teleporter>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerEntity_Teleporter> Asura_ServerEntity_Teleporter::s_xList;

Asura_ServerEntity_Teleporter::Asura_ServerEntity_Teleporter(const unsigned int uGuid)
    : Asura_Entity_Server(uGuid), m_uFlags(0)
{
    m_fFadeOutDuration = 0.25f;
    m_fFadeInDuration = 0.25f;
    m_uFadeColour = 0xff000000;
    Classification = AsuraEntityClass_Teleporter;
    m_bPerformFade = true;
    for (unsigned int u = 0; u < 1; u++)
        m_auDestinationGuids[u] = 999;
    SetNeverUpdateClient();
    s_xList.AddToList(this);
}

Asura_ServerEntity_Teleporter::~Asura_ServerEntity_Teleporter()
{
    s_xList.RemoveFromList(this);
}

Asura_ServerEntity_Teleporter *Asura_ServerEntity_Teleporter::Create(const unsigned int uGuid)
{
    return new Asura_ServerEntity_Teleporter(uGuid);
}

void Asura_ServerEntity_Teleporter::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    if (uVersion == 0) {
        xStream >> m_uFlags;
        xStream >> m_fFadeOutDuration;
        xStream >> m_fFadeInDuration;
        xStream >> m_uFadeColour;
        unsigned int uNumDestinationGuids;
        xStream >> uNumDestinationGuids;
        if (uNumDestinationGuids > 1)
            uNumDestinationGuids = 1;
        unsigned int u;
        for (u = 0; u < uNumDestinationGuids; u++)
            xStream >> m_auDestinationGuids[u];
        for (u = uNumDestinationGuids; u < 1; u++)
            m_auDestinationGuids[u] = 999;
    }
}

void Asura_ServerEntity_Teleporter::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0u;
    xStream << m_uFlags;
    xStream << m_fFadeOutDuration;
    xStream << m_fFadeInDuration;
    xStream << m_uFadeColour;
    xStream << 1u;
    for (unsigned int u = 0; u < 1; u++)
        xStream << m_auDestinationGuids[u];
}

bool Asura_ServerEntity_Teleporter::SetActive(bool bActive)
{
    if (bActive == IsActive())
        return false;
    m_bActive = bActive;
    return true;
}

bool Asura_ServerEntity_Teleporter::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_ACTIVATE:
        SetActive(true);
        return true;
    case ASURA_MSG_DEACTIVATE:
        SetActive(false);
        return true;
    case ASURA_MSGID_TELEPORT_ENTITY:
        if (m_bActive) {
            const unsigned int *puGuid = (const unsigned int *)pxMessage->m_pData;
            if (puGuid)
                Asura_Teleport_System::TeleportEntity(*puGuid, m_auDestinationGuids[0]);
        }
        return true;
    case ASURA_MSG_TRIGGER:
        if (m_bActive) {
            Asura_Message *pxTeleport = Asura_Network::CreateMessage(ASURA_MSGID_BEGIN_PLAYER_TELEPORT, sizeof(Asura_Message_BeginPlayerTeleport), 0, 0);
            if (pxTeleport) {
                Asura_Message_BeginPlayerTeleport *pxData = (Asura_Message_BeginPlayerTeleport *)pxTeleport->m_pData;
                if (pxData) {
                    pxData->m_uPlayerMask = 0;
                    if (m_bPerformFade) {
                        pxData->m_uFadeColour = m_uFadeColour;
                        pxData->m_fFadeInDuration = m_fFadeInDuration;
                        pxData->m_fFadeOutDuration = m_fFadeOutDuration;
                    } else {
                        pxData->m_uFadeColour = 0;
                    }
                    for (unsigned int u = 0; u < 1; u++) {
                        Asura_ServerEntity_TeleportDestination *pxDestination =
                            Asura_ServerEntity_TeleportDestination::FindEntity(m_auDestinationGuids[u]);
                        if (pxDestination) {
                            pxData->m_uPlayerMask |= 1 << u;
                            pxData->m_xPosition = pxDestination->m_xPosition;
                            pxData->m_xOrientation = pxDestination->m_xOrientation;
                        }
                    }
                }
                pxTeleport->m_bGuaranteed = true;
                Send(pxTeleport, ASURA_GUID_ALL_CLIENTMACHINES);
            }
        }
        return true;
    }
    return Asura_Entity_Server::HandleMessage(pxMessage);
}
