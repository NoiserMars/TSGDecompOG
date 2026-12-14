#ifndef ASURA_SERVERENTITY_DAMAGEVOLUME_H
#define ASURA_SERVERENTITY_DAMAGEVOLUME_H

#include "Asura_Entity_Server.h"
#include "Asura_HashedList.h"
#include "Asura_Bounding_Box.h"

// Damages objects inside it. Damage per second, affected object and damage types, flags (instant kill, active,
// silent kill). Update comes from the project's damage volume. Kept in one hashed list.
class Asura_ServerEntity_DamageVolume : public Asura_Entity_Server {
public:
    // Saved data, defined in the .cpp.
    struct ChunkData;

    Asura_ServerEntity_DamageVolume(unsigned int uGuid);
    virtual ~Asura_ServerEntity_DamageVolume();
protected:
    virtual void Update() = 0;
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;

    Asura_Bounding_Box m_xVolume;               // 0x14
    float m_fDamagePerSec;                      // 0x2C
    unsigned int m_uObjectTypeFlags;            // 0x30
    unsigned int m_uDamageTypeFlags;            // 0x34
    union {                                     // 0x38
        struct {
            unsigned int m_bInstantKill : 1;
            unsigned int m_bActive : 1;
            unsigned int m_bSilentKill : 1;
            unsigned int m_uUnusedDVFlags : 29;
        };
        unsigned int m_uDVFlags;
    };
private:
    static Asura_Hashed_List<Asura_ServerEntity_DamageVolume> s_xList;
};
typedef char AsuraServerEntityDamageVolumeSize[sizeof(Asura_ServerEntity_DamageVolume) == 60 ? 1 : -1];

#endif
