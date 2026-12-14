#ifndef SIMP_SERVERENTITY_STATETRIGGER_H
#define SIMP_SERVERENTITY_STATETRIGGER_H
// State trigger. Fires when the player's progress matches its conditions: levels/tutorials complete or not, last
// level played, cliches collected or not.
#include "Asura_ServerEntity_Trigger.h"
#include "Asura_HashedList.h"
#include "Asura_Mem.h"
#include "Simp_Entity_Classification.h"

// Tests the player profile's completed levels and tutorials, the last level and the collected cliches.
// Every state trigger is kept in s_xList.
class Simp_ServerEntity_StateTrigger : public Asura_ServerEntity_Trigger {
public:
    inline Simp_ServerEntity_StateTrigger(unsigned int uGUID);
    virtual ~Simp_ServerEntity_StateTrigger();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual bool IsTriggered();
    virtual bool IsFilledFromChunkBuffer() const { return false; }

    bool m_bFired;                                                                   // 0x20 set once the trigger has fired
    unsigned int m_uLevelsComplete;
    unsigned int m_uLevelsIncomplete;
    unsigned int m_uLastLevel;                                                       // 0x2C the last level played (999: any level)
    unsigned int m_uTutorialsComplete;
    unsigned int m_uTutorialsIncomplete;
    unsigned char m_aucClichesCollected[5];                                          // 0x38 cliches that must be collected
    unsigned char m_aucClichesUncollected[5];                                        // 0x3D cliches that must not be collected
    static Asura_Hashed_List<Simp_ServerEntity_StateTrigger> s_xList;
};

typedef char SimpServerStateTriggerSize[sizeof(Simp_ServerEntity_StateTrigger) == 0x44 ? 1 : -1];

// Starts with no conditions and any level, takes the state-trigger classification, clears both cliche sets,
// joins the list.
inline Simp_ServerEntity_StateTrigger::Simp_ServerEntity_StateTrigger(unsigned int uGUID)
    : Asura_ServerEntity_Trigger(uGUID), m_bFired(false), m_uLevelsComplete(0), m_uLevelsIncomplete(0), m_uLastLevel(999),
      m_uTutorialsComplete(0), m_uTutorialsIncomplete(0)
{
    Classification = SIMP_ENTITYCLASS_STATETRIGGER;
    memset(m_aucClichesCollected, 0, sizeof(m_aucClichesCollected));
    memset(m_aucClichesUncollected, 0, sizeof(m_aucClichesUncollected));
    s_xList.AddToList(this);
}

#endif
