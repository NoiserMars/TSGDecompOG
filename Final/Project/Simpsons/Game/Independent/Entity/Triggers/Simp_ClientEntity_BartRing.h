#ifndef SIMP_CLIENTENTITY_BARTRING_H
#define SIMP_CLIENTENTITY_BARTRING_H
#include "Asura_ClientEntity_Trigger.h"
#include "Asura_HashedList.h"

// Client half of a ring cloud (Bart Wings Wii moment). Placed in the level, shown with a particle effect. Every
// ring cloud kept in a list.
class Simp_ClientEntity_BartRing : public Asura_ClientEntity_Trigger {
public:
    Simp_ClientEntity_BartRing(unsigned int uGuid);
    virtual ~Simp_ClientEntity_BartRing();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBfr);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    // Starts the cloud's particle effect. Defined in the .cpp.
    inline void StartPFXEffect();

    static Asura_Hashed_List<Simp_ClientEntity_BartRing> s_xList;

    // Never reports itself triggered or untriggered.

    virtual bool IsTriggered() { return false; }
    virtual bool IsUnTriggered() { return false; }

    // No activation, trigger or destruction behaviour of its own.
    virtual void OnActivation() {}
    virtual void OnDeactivation() {}
    virtual void OnTrigger() {}
    virtual void OnDestruction() {}
    virtual void OnUnTrigger() {}

    virtual bool SendMessagesOnClient() { return false; }

    Asura_Vector_3 GetPosition() const { return m_xPosition; }

    Asura_Vector_3 m_xPosition;                                                       // 0x14
    int m_iScore;                                                                     // 0x20 score the cloud is worth
    Asura_Matrix_3x3 m_xOrientation;                                                  // 0x24
    unsigned int m_uPFXEffectID;                                                      // 0x48 particle effect
    bool m_bInitialised;                                                              // 0x4C
};

// Layout checks
#define SIMP_CLIENT_BARTRING_OFFSET(member, offset) \
    typedef char SimpClientBartRing_##member##_offset[(unsigned)&((Simp_ClientEntity_BartRing *)0)->member == offset ? 1 : -1]
SIMP_CLIENT_BARTRING_OFFSET(m_xPosition, 20);
SIMP_CLIENT_BARTRING_OFFSET(m_iScore, 32);
SIMP_CLIENT_BARTRING_OFFSET(m_xOrientation, 36);
SIMP_CLIENT_BARTRING_OFFSET(m_uPFXEffectID, 72);
SIMP_CLIENT_BARTRING_OFFSET(m_bInitialised, 76);
#undef SIMP_CLIENT_BARTRING_OFFSET
typedef char SimpClientBartRingSize[sizeof(Simp_ClientEntity_BartRing) == 96 ? 1 : -1];

#endif
