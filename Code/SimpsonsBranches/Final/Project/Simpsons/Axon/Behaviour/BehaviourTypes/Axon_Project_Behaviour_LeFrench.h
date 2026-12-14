#ifndef AXON_PROJECT_BEHAVIOUR_LEFRENCH_H
#define AXON_PROJECT_BEHAVIOUR_LEFRENCH_H
#include "Axon_BehaviourViews.h"

class Asura_Message;
class Axon_Knowledge;
// French man/woman NPCs (Medal of Homer only). Guards an area by moving between guard points; can run away,
// investigate a threat or attack the brain's current target.
class Axon_Project_Behaviour_LeFrench : public Axon_Project_Behaviour {
public:
    enum State {
        UNSET, AT_GP, HEADING_TO_NEW_GP, RUNNING_AWAY, INVESTIGATING, ATTACKING   // 4 investigate, 5 attack
    };

    Axon_Project_Behaviour_LeFrench(Axon_Project_Brain *pxBrain);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Update(const float fTimeslice);
    virtual void ResetState();
    void SwitchToState(const unsigned int uState, Asura_Message *pxMessage = 0);
    inline bool CheckVisionKnowledge(Axon_Knowledge *&pxThreatKnowledge);
    inline bool CheckHearingKnowledge(Axon_Knowledge *&pxThreatKnowledge);
    inline bool CheckTouchKnowledge(Axon_Knowledge *&pxThreatKnowledge);

    State m_eState;                             // 0x1C
    float m_fStateTimer;                        // 0x20
    float m_fMinWaitTime;                       // 0x24
    float m_fMaxWaitTime;                       // 0x28
    float m_fWaitTime;                          // 0x2C
    unsigned int m_uCurrentGuardPoint;          // 0x30
    unsigned int m_uPreviousGuardPoint;         // 0x34
    unsigned int m_auPlayerCharacterGuids[4];   // 0x38
};
typedef char AxonProjectBehaviourLeFrenchSize[sizeof(Axon_Project_Behaviour_LeFrench) == 72 ? 1 : -1];

#endif
