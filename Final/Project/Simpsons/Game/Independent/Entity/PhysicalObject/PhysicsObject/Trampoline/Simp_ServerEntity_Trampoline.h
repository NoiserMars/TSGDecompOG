#ifndef SIMP_SERVERENTITY_TRAMPOLINE_H
#define SIMP_SERVERENTITY_TRAMPOLINE_H
// Server-side trampoline. A physics object that flings the actors landing on it.
#include "Axon_PickupViews.h"
#include "Asura_HashedList.h"

class Asura_Chunk_Stream;

// Flings any actor landing on it upwards at its bounce velocity (towards the target point if it has one), plays a
// sound event on the hit. All trampolines in s_xList.
class Simp_ServerEntity_Trampoline : public Simp_ServerEntity_PhysicsObject {
public:
    Simp_ServerEntity_Trampoline(unsigned int uGUID);
    virtual ~Simp_ServerEntity_Trampoline();
    virtual void Update();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);

    unsigned int m_uSoundEventOnHitHash;                    // 0x5C
    Asura_Vector_3 m_xBounce;                               // 0x60 the bounce velocity (0, 5, 0 at construction)
    Asura_Vector_3 m_xTarget;                               // 0x6C where the actor should land
    union {
        unsigned int m_uTrampolineFlags;                    // 0x78
        struct {
            unsigned int m_bHasTarget : 1;                  // bit 31
            unsigned int m_uUnusedTrampolineFlags : 31;
        };
    };

    static Asura_Hashed_List<Simp_ServerEntity_Trampoline> s_xList;
};
typedef char SimpServerTrampolineHashOffset[(unsigned)&((Simp_ServerEntity_Trampoline *)0)->m_uSoundEventOnHitHash == 92 ? 1 : -1];
typedef char SimpServerTrampolineFlagsOffset[(unsigned)&((Simp_ServerEntity_Trampoline *)0)->m_uTrampolineFlags == 120 ? 1 : -1];
typedef char SimpServerTrampolineSize[sizeof(Simp_ServerEntity_Trampoline) == 248 ? 1 : -1];

#endif
