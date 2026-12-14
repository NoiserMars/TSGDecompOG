#ifndef SIMP_SERVERENTITY_LIFT_H
#define SIMP_SERVERENTITY_LIFT_H
// Server lift: the Simp physical object plus the engine lift, and the alpha sent to the client.
#include "Axon_PickupViews.h"
#include "Asura_ServerEntity_Lift.h"
#include "Asura_HashedList.h"

class Asura_Message;
class Asura_Chunk_Stream;

// Server lift. Overrides the physical object's and the engine lift's update, messages, chunk read/write and
// client update. Every lift is kept in s_xList.
class Simp_ServerEntity_Lift : public Simp_ServerEntity_PhysicalObject, public virtual Asura_ServerEntity_Lift {
public:
    Simp_ServerEntity_Lift(unsigned int uGUID);
    virtual ~Simp_ServerEntity_Lift();
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void Update();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual void MakeClientUpdateMessage();

    float m_fAlpha;   // 0x28 the alpha sent to the client (1.0 at construction)

    static Asura_Hashed_List<Simp_ServerEntity_Lift> s_xList;
};
typedef char SimpServerLiftAlphaOffset[(unsigned)&((Simp_ServerEntity_Lift *)0)->m_fAlpha == 40 ? 1 : -1];
typedef char SimpServerLiftSize[sizeof(Simp_ServerEntity_Lift) == 188 ? 1 : -1];

#endif
