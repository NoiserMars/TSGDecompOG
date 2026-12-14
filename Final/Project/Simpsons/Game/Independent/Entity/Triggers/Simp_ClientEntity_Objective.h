#ifndef SIMP_CLIENTENTITY_OBJECTIVE_H
#define SIMP_CLIENTENTITY_OBJECTIVE_H

// Client objective.
#include "Asura_ClientEntity_Trigger.h"
#include "Asura_HashedList.h"
#include "Asura_List.h"

// Client-side level objective: number, state (incomplete/complete/failed), description text. Kept in a sorted
// list that the menus' objective screens read.
class Simp_ClientEntity_Objective : public Asura_ClientEntity_Trigger {
public:
    enum STATE { INCOMPLETE, COMPLETE, FAILED };

    Simp_ClientEntity_Objective(unsigned int uGuid);
    virtual ~Simp_ClientEntity_Objective();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    // Localised text page for the objectives.
    unsigned int GetObjectiveLocalisedPageID() const;
    static int Compare(const Simp_ClientEntity_Objective &xOne, const Simp_ClientEntity_Objective &xTwo);
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void Update();

    virtual bool IsTriggered() { return false; }
    virtual bool SendMessagesOnClient() { return true; }

    static Asura_Hashed_List<Simp_ClientEntity_Objective> s_xList;
    static Asura_List<Simp_ClientEntity_Objective> s_xSortedList;

    int m_iObjectiveNumber;                 // 0x14
    STATE m_eState;                         // 0x18
    unsigned int m_uTextID;                 // 0x1C
    unsigned int m_uObjectiveFlags;         // 0x20 server's flags. Top bit completes the objective
};
// Layout checks
typedef char SimpObjectiveNumberOffset[(unsigned int)&((Simp_ClientEntity_Objective *)0)->m_iObjectiveNumber == 20 ? 1 : -1];
typedef char SimpObjectiveTextOffset[(unsigned int)&((Simp_ClientEntity_Objective *)0)->m_uTextID == 28 ? 1 : -1];
typedef char SimpObjectiveFlagsOffset[(unsigned int)&((Simp_ClientEntity_Objective *)0)->m_uObjectiveFlags == 32 ? 1 : -1];
typedef char SimpObjectiveSize[sizeof(Simp_ClientEntity_Objective) == 52 ? 1 : -1];

#endif
