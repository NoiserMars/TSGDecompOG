// Proxy trigger. While forwarding is on (52 / 53), every other message it gets goes to the guids in its target list.
// 54 / 56 add a target whose entity has the target classification (56 clears the list first); 55 removes one. First
// data word = the guid. Guid 999 is "none".
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_ProxyTrigger.h"
#include "Asura_CombinedList.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerEntity_ProxyTrigger::Asura_ServerEntity_ProxyTrigger(unsigned int uGuid)
    : Asura_Entity_Server(uGuid)
{
    Classification = AsuraEntityClass_ProxyTrigger;
    m_iTargetClass = 0;
    m_uProxyFlags = ASURA_PROXYTRIGGER_FLAG_FORWARDING;
    SetNeverUpdateClient();
}

Asura_ServerEntity_ProxyTrigger::~Asura_ServerEntity_ProxyTrigger()
{
}

void Asura_ServerEntity_ProxyTrigger::CreateFromChunkBuffer(unsigned int uGuid, const char *pcChunkBuffer)
{
    Asura_ServerEntity_ProxyTrigger *pxTrigger = new Asura_ServerEntity_ProxyTrigger(uGuid);
    Asura_Chunk_Memory_Stream xStream((const unsigned char *)pcChunkBuffer, 10000);
    pxTrigger->ReadFromChunkStream(xStream);
}

void Asura_ServerEntity_ProxyTrigger::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    if (iVersion >= 1)
        Asura_Entity_Server::ReadFromChunkStream(xStream);
    xStream >> m_uProxyFlags;
    xStream >> m_iTargetClass;
    unsigned int uNumTargets;
    xStream >> uNumTargets;
    for (unsigned int i = 0; i < uNumTargets; i++) {
        unsigned int uGuid;
        xStream >> uGuid;
        m_xTargetList.AddToBack(uGuid);
    }
}

void Asura_ServerEntity_ProxyTrigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1;
    Asura_Entity_Server::WriteToChunkStream(xStream);
    xStream << m_uProxyFlags;
    xStream << m_iTargetClass;
    xStream << m_xTargetList.GetSize();
    for (Asura_ListElt<unsigned int> *pxElt = m_xTargetList.m_pxBack; pxElt; pxElt = pxElt->m_pxNext)
        xStream << pxElt->m_xData;
}

bool Asura_ServerEntity_ProxyTrigger::HandleMessage(const Asura_Message *pxMessage)
{
    if (IsDestroyed())
        return true;
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_PROXY_ACTIVATE:
            m_uProxyFlags |= ASURA_PROXYTRIGGER_FLAG_FORWARDING;
            return true;
        case ASURA_MSG_PROXY_DEACTIVATE:
            m_uProxyFlags &= ~ASURA_PROXYTRIGGER_FLAG_FORWARDING;
            return true;
        case ASURA_MSG_PROXY_ADDTARGET:
        case ASURA_MSG_PROXY_REMOVETARGET:
        case ASURA_MSG_PROXY_SETTARGET: {
            unsigned int uGuid = *(const unsigned int *)pxMessage->m_pData;
            if ((int)pxMessage->m_usMsgID == ASURA_MSG_PROXY_REMOVETARGET) {
                Asura_ListElt<unsigned int> *pxElt = m_xTargetList.Find(uGuid);
                if (pxElt)
                    m_xTargetList.Remove(pxElt);
            } else {
                if ((int)pxMessage->m_usMsgID == ASURA_MSG_PROXY_SETTARGET)
                    m_xTargetList.Clear();
                if (uGuid != ASURA_GUID_UNREGISTERED && !m_xTargetList.Find(uGuid)) {
                    Asura_Entity_Server *pxTarget = Asura_Entity_Server::FindEntity(uGuid);
                    if (pxTarget && m_iTargetClass == pxTarget->Classification)
                        m_xTargetList.AddToBack(uGuid);
                }
            }
            return true;
        }
        default:
            if (m_uProxyFlags & ASURA_PROXYTRIGGER_FLAG_FORWARDING) {
                for (Asura_ListElt<unsigned int> *pxElt = m_xTargetList.m_pxBack; pxElt; pxElt = pxElt->m_pxNext)
                    Asura_Network::Forward(pxMessage, pxElt->m_xData, Guid, false);
            }
            return true;
        }
    }
    return false;
}
