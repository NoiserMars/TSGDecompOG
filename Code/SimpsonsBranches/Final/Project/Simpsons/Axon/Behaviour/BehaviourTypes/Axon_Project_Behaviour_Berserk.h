#ifndef AXON_PROJECT_BEHAVIOUR_BERSERK_H
#define AXON_PROJECT_BEHAVIOUR_BERSERK_H
#include "Axon_BehaviourViews.h"
// Berserk behaviour. Steps through its states on a timer and goes after a target.
class Axon_Project_Behaviour_Berserk : public Axon_Project_Behaviour {
public:
    Axon_Project_Behaviour_Berserk(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Berserk();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause();
    virtual void Unpause() {}
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual void Update(const float fTimeslice) {}
    bool CreateGetToBehaviour(const Asura_Vector_3 &xPosition, unsigned int uTargetGuid);

    int m_iState;                           // 0x1C 0..5
    float m_fStateTimer;                    // 0x20
    unsigned int m_uTargetGuid;             // 0x24 starts at 999
    bool m_bResetStateTimer;                // 0x28 restarts the timer on each state change
};
typedef char AxonProjectBehaviourBerserkSize[sizeof(Axon_Project_Behaviour_Berserk) == 44 ? 1 : -1];

#endif
