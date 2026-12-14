#ifndef SIMP_SERVERENTITY_OBJECTIVE_H
#define SIMP_SERVERENTITY_OBJECTIVE_H
// Objective trigger for one numbered objective with its text. A message marks the objective complete.
#include "Asura_ServerEntity_Trigger.h"
#include "Asura_HashedList.h"
#include "Simp_Entity_Classification.h"

// Trigger for one numbered objective and its text. Every objective is kept in s_xList.
class Simp_ServerEntity_Objective : public Asura_ServerEntity_Trigger {
public:
    inline Simp_ServerEntity_Objective(unsigned int uGUID);
    virtual ~Simp_ServerEntity_Objective();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual bool IsTriggered() { return false; }
    virtual bool IsFilledFromChunkBuffer() const { return false; }

    unsigned int m_uObjectiveFlags;   // 0x20 flags, top bit set when the objective is complete
    int m_iObjectiveNumber;   // 0x24
    unsigned int m_uTextID;   // 0x28 the objective's text
    static Asura_Hashed_List<Simp_ServerEntity_Objective> s_xList;
};

typedef char SimpServerObjectiveSize[sizeof(Simp_ServerEntity_Objective) == 0x2c ? 1 : -1];

// Starts with no flags and objective -1, takes the objective classification and joins the list.
inline Simp_ServerEntity_Objective::Simp_ServerEntity_Objective(unsigned int uGUID)
    : Asura_ServerEntity_Trigger(uGUID), m_uObjectiveFlags(0), m_iObjectiveNumber(-1)
{
    Classification = SIMP_ENTITYCLASS_OBJECTIVE;
    s_xList.AddToList(this);
}

#endif
