#ifndef AXON_PROJECT_BEHAVIOUR_DODGE_H
#define AXON_PROJECT_BEHAVIOUR_DODGE_H
#include "Axon_Project_Behaviour_Strafe.h"
// Sideways dodge, built on the strafe behaviour. Turns off the tactical system's character avoidance while it
// runs and puts it back afterwards.
class Axon_Project_Behaviour_Dodge : public Axon_Project_Behaviour_Strafe {
public:
    Axon_Project_Behaviour_Dodge(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Dodge();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause();
    virtual void Unpause() {}
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual void Update(const float fTimeslice) {}

    int m_iState;                           // 0x20
    Asura_Vector_3 m_xDodgeDirection;       // 0x24
    bool m_bDodgeFlag;                      // 0x30
    bool m_bOldUseCharAvoid;                // 0x31 the character-avoidance setting to restore
};
typedef char AxonProjectBehaviourDodgeSize[sizeof(Axon_Project_Behaviour_Dodge) == 52 ? 1 : -1];

#endif
