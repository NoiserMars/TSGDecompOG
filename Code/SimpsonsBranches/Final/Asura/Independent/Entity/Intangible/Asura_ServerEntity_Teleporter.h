#ifndef ASURA_SERVERENTITY_TELEPORTER_H
#define ASURA_SERVERENTITY_TELEPORTER_H

#include "Asura_Entity_Server.h"
#include "Asura_HashedList.h"
// Teleports players to a destination entity on command, optional fade out / in in a set colour. Kept in a list
// keyed by guid.
class Asura_ServerEntity_Teleporter : public Asura_Entity_Server {
public:
    Asura_ServerEntity_Teleporter(const unsigned int uGuid);
private:
    virtual ~Asura_ServerEntity_Teleporter();
public:
    static Asura_ServerEntity_Teleporter *Create(const unsigned int uGuid);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual int GetChunkBufferSize() { return 0; }
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool SetActive(bool bActive);
    bool IsActive() const { return m_bActive; }

private:
    union {                                     // 0x14
        unsigned int m_uFlags;
        struct {
            unsigned int m_bActive : 1;
            unsigned int m_bPerformFade : 1;
        };
    };
    float m_fFadeOutDuration;                   // 0x18
    float m_fFadeInDuration;                    // 0x1C
    unsigned int m_uFadeColour;                 // 0x20
    unsigned int m_auDestinationGuids[1];       // 0x24
    static Asura_Hashed_List<Asura_ServerEntity_Teleporter> s_xList;
};
typedef char AsuraServerEntityTeleporterSize[sizeof(Asura_ServerEntity_Teleporter) == 40 ? 1 : -1];

#endif
