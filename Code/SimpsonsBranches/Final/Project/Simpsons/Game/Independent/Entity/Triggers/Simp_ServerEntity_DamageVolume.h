#ifndef SIMP_SERVERENTITY_DAMAGEVOLUME_H
#define SIMP_SERVERENTITY_DAMAGEVOLUME_H
#include "Asura_ServerEntity_DamageVolume.h"
#include "Asura_Vector_3.h"
#include "Asura_Guid.h"

class Simp_ServerEntity_Actor;

// Game-side damage volume. Damages players and NPCs in it: entry damage once, then per second. Can stop the
// camera on a kill, or deactivate NPCs instead of hurting them. Dazed player -> a death volume's respawn point,
// else the player's own respawn pos. Every one kept in s_xList.
class Simp_ServerEntity_DamageVolume : public Asura_ServerEntity_DamageVolume {
public:
    Simp_ServerEntity_DamageVolume(unsigned int uGuid)
        : Asura_ServerEntity_DamageVolume(uGuid), m_uAllSimpDVFlags(0), m_fEntryDamage(0.0f), m_uDeathVolumeGuid(ASURA_GUID_UNREGISTERED)
    {
        for (unsigned int u = 0; u < 4; ++u)
        {
            m_auActorsInVolume[u] = 999;
            m_auActorsInVolumeLastFrame[u] = 999;
        }

        s_xList.AddToList(this);
    }
    virtual ~Simp_ServerEntity_DamageVolume();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    // True if any damage volume contains the position.
    static bool IsPositionInAnyDamageVolume(Asura_Vector_3 xPosition);
    static Asura_Hashed_List<Simp_ServerEntity_DamageVolume> s_xList;
protected:
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    void ApplyDamageToActor(const Simp_ServerEntity_Actor *pxActor);
    // Sends a guaranteed message with no data from this volume to an entity.
    inline void SendMessageTo(unsigned short usMsgID, unsigned int uTo) const;
    unsigned int GetDeathVolumeGuid() const { return m_uDeathVolumeGuid; }

    union {                                             // 0x3C
        struct {
            unsigned int m_bStopCamera : 1;
            unsigned int m_bKnockBack : 1;
            unsigned int m_bDeactivateActor : 1;
            unsigned int m_uUnusedSimpDVFlags : 29;
        };
        unsigned int m_uAllSimpDVFlags;
    };
    // Dealt once when an actor enters the volume.
    float m_fEntryDamage;                               // 0x40
    // The actors found in the volume this frame and last frame (999 for a free slot).
    unsigned int m_auActorsInVolume[4];                 // 0x44
    unsigned int m_auActorsInVolumeLastFrame[4];        // 0x54
    // The death volume whose respawn points a dazed player is put back at, or 999.
    unsigned int m_uDeathVolumeGuid;                    // 0x64
};
typedef char SimpServerEntityDamageVolumeSize[sizeof(Simp_ServerEntity_DamageVolume) == 104 ? 1 : -1];

#endif
