#ifndef AXON_PROJECT_BEHAVIOUR_INVESTIGATE_H
#define AXON_PROJECT_BEHAVIOUR_INVESTIGATE_H
#include "Axon_BehaviourViews.h"

class Axon_Knowledge;
// Investigates a sensed threat. Goes to the threat's position, looks around, then either finds it or gives up.
class Axon_Project_Behaviour_Investigate : public Axon_Project_Behaviour {
public:
    enum State {
        UNSET, FOUND_THREAT, GIVING_UP, LOOKING_AROUND, LOST_THREAT, MOVING_TO_THREAT_POSITION
    };
    Axon_Project_Behaviour_Investigate(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Investigate();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause() {}
    virtual void Unpause() {}
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual void Update(const float fTimeslice);
    Axon_Knowledge *GetThreatKnowledge();

    State m_eState;                         // 0x1C
    float m_fStateTimer;                    // 0x20
    int m_uSenseType;                       // 0x24 the sense that reported the threat
    unsigned int m_uThreatKnowledgeID;      // 0x28
    unsigned int m_uThreatSourceGuid;       // 0x2C
    unsigned int m_uTargetFoundGuid;        // 0x30
};
typedef char AxonProjectBehaviourInvestigateSize[sizeof(Axon_Project_Behaviour_Investigate) == 52 ? 1 : -1];

#endif
