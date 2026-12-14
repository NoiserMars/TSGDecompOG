#ifndef SIMP_SERVERENTITY_UPDRAFT_H
#define SIMP_SERVERENTITY_UPDRAFT_H
// Updraft. A column of rising air that lifts actors while it's active.
#include "Axon_PickupViews.h"
#include "Asura_HashedList.h"

class Asura_Message;
class Asura_Chunk_Stream;
class Asura_Vector_3;

// Vertical column (height, radius); pushes actors up at its speed while active. GetTotalInfluence = sum of every
// updraft's push at a point. All updrafts in s_xList.
class Simp_ServerEntity_Updraft : public Simp_ServerEntity_PhysicalObject {
public:
    Simp_ServerEntity_Updraft(unsigned int uGUID);
    virtual ~Simp_ServerEntity_Updraft();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool IsActive() const { return m_bIsActive; }
    static float GetTotalInfluence(const Asura_Vector_3 &xSample);
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMsg);

    // This updraft's push at a point, and the active-flag setter.
    // NOTE: GetInfluence is out of line and only GetTotalInfluence's inlined copy is used, so the build drops it.
    float GetInfluence(const Asura_Vector_3 &xSample) const;
    inline void SetIsActive(bool bIsActive);

    union {
        unsigned int m_uUpdraftFlags;                                                 // 0x24
        struct {
            unsigned int m_bIsActive : 1;
            unsigned int SpareBits_ActorFlags : 31;
        };
    };
    float m_fHeight;                                                                  // 0x28 (10.0 at construction)
    float m_fRadius;                                                                  // 0x2C (2.0)
    float m_fSpeed;                                                                   // 0x30 (10.0)

    static Asura_Hashed_List<Simp_ServerEntity_Updraft> s_xList;
};
typedef char SimpServerUpdraftFlagsOffset[(unsigned)&((Simp_ServerEntity_Updraft *)0)->m_uUpdraftFlags == 36 ? 1 : -1];
typedef char SimpServerUpdraftSpeedOffset[(unsigned)&((Simp_ServerEntity_Updraft *)0)->m_fSpeed == 48 ? 1 : -1];
typedef char SimpServerUpdraftSize[sizeof(Simp_ServerEntity_Updraft) == 160 ? 1 : -1];

#endif
