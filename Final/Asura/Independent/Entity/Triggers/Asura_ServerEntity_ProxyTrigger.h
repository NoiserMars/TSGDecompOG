#ifndef ASURA_SERVERENTITY_PROXYTRIGGER_H
#define ASURA_SERVERENTITY_PROXYTRIGGER_H

#include "Asura_Entity_Server.h"
#include "Asura_LinkList.h"

// Forwards messages to a list of target entities of a given class.
class Asura_ServerEntity_ProxyTrigger : public Asura_Entity_Server {
public:
    // The proxy flags.
    enum {
        ASURA_PROXYTRIGGER_FLAG_FORWARDING = 0x01
    };
    Asura_ServerEntity_ProxyTrigger(unsigned int uGuid);
    virtual ~Asura_ServerEntity_ProxyTrigger();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *pcChunkBuffer);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    int m_iTargetClass;                         // 0x14
    Asura_LinkList<unsigned int> m_xTargetList; // 0x18 target guids
    unsigned int m_uProxyFlags;                 // 0x20 bit 0: forwarding on
};
typedef char AsuraServerEntityProxyTriggerSize[sizeof(Asura_ServerEntity_ProxyTrigger) == 36 ? 1 : -1];

#endif
