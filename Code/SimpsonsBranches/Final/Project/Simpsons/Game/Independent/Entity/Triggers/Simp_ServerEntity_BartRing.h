#ifndef SIMP_SERVERENTITY_BARTRING_H
#define SIMP_SERVERENTITY_BARTRING_H
#include "Asura_ServerEntity_Trigger.h"
#include "Asura_HashedList.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"

class Asura_Chunk_Stream;
class Asura_Message;
class Simp_ServerEntity_Bart;

// Server side of a ring cloud (Bart Wings Wii moment). Bart tests every ring cloud each frame for a pass
// through. Triggers once, remembers the actor that triggered it.
class Simp_ServerEntity_BartRing : public Asura_ServerEntity_Trigger {
public:
    // NOTE: no out-of-line copy of the ctor; CreateFromChunkBuffer is its only user.
    Simp_ServerEntity_BartRing(unsigned int uGuid);
    virtual ~Simp_ServerEntity_BartRing();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBfr);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Reset();
    virtual bool IsTriggered();
    virtual void OnTrigger();
    // Tests whether Bart passed through the ring cloud since the last frame.
    void TestActor(const Simp_ServerEntity_Bart *pxBart);

    static Asura_Hashed_List<Simp_ServerEntity_BartRing> s_xList;

    Asura_Vector_3 m_xPosition;                                                       // 0x20
    int m_iScore;                                                                     // 0x2C the score the ring is worth
    Asura_Matrix_3x3 m_xOrientation;                                                  // 0x30
    unsigned int m_uLastActorToTrigger;                                               // 0x54
    bool m_bAlreadyTriggered;                                                         // 0x58

    virtual bool IsFilledFromChunkBuffer() const { return false; }
};

// Layout checks
#define SIMP_SERVER_BARTRING_OFFSET(member, offset) \
    typedef char SimpServerBartRing_##member##_offset[(unsigned)&((Simp_ServerEntity_BartRing *)0)->member == offset ? 1 : -1]
SIMP_SERVER_BARTRING_OFFSET(m_xPosition, 32);
SIMP_SERVER_BARTRING_OFFSET(m_iScore, 44);
SIMP_SERVER_BARTRING_OFFSET(m_xOrientation, 48);
SIMP_SERVER_BARTRING_OFFSET(m_uLastActorToTrigger, 84);
SIMP_SERVER_BARTRING_OFFSET(m_bAlreadyTriggered, 88);
#undef SIMP_SERVER_BARTRING_OFFSET
typedef char SimpServerBartRingSize[sizeof(Simp_ServerEntity_BartRing) == 92 ? 1 : -1];

#endif
