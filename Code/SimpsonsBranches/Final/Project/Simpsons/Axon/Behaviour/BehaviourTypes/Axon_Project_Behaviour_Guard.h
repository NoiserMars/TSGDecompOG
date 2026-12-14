#ifndef AXON_PROJECT_BEHAVIOUR_GUARD_H
#define AXON_PROJECT_BEHAVIOUR_GUARD_H
#include "Axon_BehaviourViews.h"
// Guards an area. Waits at a guard point, then heads to a new one.
class Axon_Project_Behaviour_Guard : public Axon_Project_Behaviour {
public:
    enum State {
        UNSET, AT_GP, HEADING_TO_NEW_GP
    };
    Axon_Project_Behaviour_Guard(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Guard();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause() {}
    virtual void Unpause() {}
    virtual void PerFrameUpdate(const float fTimeslice) {}
    virtual void Update(const float fTimeslice);
    virtual void ResetState();

    State m_eState;                         // 0x1C
    float m_fStateTimer;                    // 0x20
    float m_fMinWaitTime;                   // 0x24
    float m_fMaxWaitTime;                   // 0x28
    float m_fWaitTime;                      // 0x2C
    unsigned int m_uCurrentGuardPoint;      // 0x30
    unsigned int m_uPreviousGuardPoint;     // 0x34
};
typedef char AxonProjectBehaviourGuardSize[sizeof(Axon_Project_Behaviour_Guard) == 56 ? 1 : -1];

#endif
