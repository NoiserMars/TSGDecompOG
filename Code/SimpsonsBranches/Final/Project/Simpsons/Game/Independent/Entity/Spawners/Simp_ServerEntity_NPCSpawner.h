#ifndef SIMP_SERVERENTITY_NPCSPAWNER_H
#define SIMP_SERVERENTITY_NPCSPAWNER_H
// NPC spawner: copies of a base NPC at its pos, up to a max count, on random timers. Messages change the max
// count and timers.
#include "Asura_Attractor_EntityViews.h"
#include "Asura_HashedList.h"

class Simp_ServerActor_NPC;

// New max number of spawned NPCs.
class Simp_Msg_ChangeNumMaxSpawnees {
public:
    unsigned int m_uNumMaxNPCSpawnees;
};

// New spawn timer range.
class Simp_Msg_ChangeSpawnTimers {
public:
    float m_fMaxSpawnTimer;
    float m_fMinSpawnTimer;
};

// Spawns base NPC copies at its pos/orientation, up to m_uMaxSpawnedNPCs at once. Random wait between the min
// and max timer between spawns. Every spawner kept in s_xList.
class Simp_ServerEntity_NPCSpawner : public Asura_Entity_Server {
public:
    Simp_ServerEntity_NPCSpawner(unsigned int uGUID);
    virtual ~Simp_ServerEntity_NPCSpawner();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void PostLoadInitialise();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    void SpawnNPC();
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual bool CanBeSavedToChunk() const { return true; }
    static Asura_Hashed_List<Simp_ServerEntity_NPCSpawner> s_xList;
    Asura_Matrix_3x3 m_xOrientation;                      // 0x14
    Asura_Vector_3 m_xPosition;                           // 0x38
    unsigned int m_uBaseNPCGuid;                          // 0x44 the guid of the NPC that is copied
    Simp_ServerActor_NPC *m_pxBaseNPC;                    // 0x48
    unsigned int m_uMaxSpawnedNPCs;                       // 0x4C
    unsigned int *m_puSpawnedNPCGuids;                    // 0x50 the guids of the spawned NPCs
    float m_fMaxSpawnTimer;                               // 0x54
    float m_fMinSpawnTimer;                               // 0x58
    float m_fTimeSinceLastSpawn;                          // 0x5C
    float m_fTimeUntilNextSpawn;                          // 0x60
    union {
        unsigned int m_uSpawnerFlags;                     // 0x64
        struct {
            unsigned int m_bOnlyTriggerByMessage : 1;
            unsigned int m_bIsActive : 1;
            unsigned int SpareBits_ChunkedActorFlags : 30;
        };
    };
};
typedef char SimpNPCSpawnerFlagsOffset[(unsigned)&((Simp_ServerEntity_NPCSpawner *)0)->m_uSpawnerFlags == 100 ? 1 : -1];
typedef char SimpNPCSpawnerSize[sizeof(Simp_ServerEntity_NPCSpawner) == 104 ? 1 : -1];

#endif
