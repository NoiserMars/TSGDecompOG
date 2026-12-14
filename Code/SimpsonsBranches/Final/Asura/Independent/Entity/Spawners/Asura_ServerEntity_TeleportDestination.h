#ifndef ASURA_SERVERENTITY_TELEPORTDESTINATION_H
#define ASURA_SERVERENTITY_TELEPORTDESTINATION_H

#include "Asura_Entity_Server.h"
#include "Asura_HashedList.h"
#include "Asura_StreamValueViews.h"   // Asura_Vector_3, Asura_Quat
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// Teleport destination; pos + orientation teleported entities arrive at. Kept in a list keyed by guid.
class Asura_ServerEntity_TeleportDestination : public Asura_Entity_Server {
public:
    inline Asura_ServerEntity_TeleportDestination(unsigned int uGuid);
protected:
    virtual ~Asura_ServerEntity_TeleportDestination();
public:
    static Asura_ServerEntity_TeleportDestination *Create(const unsigned int uGuid);
    static Asura_ServerEntity_TeleportDestination *FindEntity(unsigned int guid);
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    Asura_Vector_3 m_xPosition;                 // 0x14
    Asura_Quat m_xOrientation;                  // 0x20
private:
    static Asura_Hashed_List<Asura_ServerEntity_TeleportDestination> s_xList;
};
typedef char AsuraServerEntityTeleportDestinationSize[sizeof(Asura_ServerEntity_TeleportDestination) == 48 ? 1 : -1];

inline Asura_ServerEntity_TeleportDestination::Asura_ServerEntity_TeleportDestination(unsigned int uGuid)
    : Asura_Entity_Server(uGuid)
{
    Classification = AsuraEntityClass_TeleportDestination;
    SetNeverUpdateClient();
    s_xList.AddToList(this);
}

// Finds a live destination by guid; 999 finds nothing.
inline Asura_ServerEntity_TeleportDestination *Asura_ServerEntity_TeleportDestination::FindEntity(unsigned int uGuid)
{
    Asura_ServerEntity_TeleportDestination *entity;
    Asura_Hashed_Node<Asura_ServerEntity_TeleportDestination> *node;
    if (uGuid == ASURA_GUID_UNREGISTERED) return 0;
    for (node = s_xList.m_ppxHeadOfList[uGuid & (s_xList.m_uHashSize - 1)]; node; node = node->m_pxNext) {
        entity = node->m_pxObject;
        if (uGuid == entity->GetGuid() && !entity->IsDestroyed() && !node->m_bDeleted)
            return entity;
    }
    return 0;
}

#endif
