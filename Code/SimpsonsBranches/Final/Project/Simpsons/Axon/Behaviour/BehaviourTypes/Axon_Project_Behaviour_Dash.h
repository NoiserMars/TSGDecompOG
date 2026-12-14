#ifndef AXON_PROJECT_BEHAVIOUR_DASH_H
#define AXON_PROJECT_BEHAVIOUR_DASH_H
#include "Axon_BehaviourViews.h"

// NPC dash attack. Walks into range of its threat, aims, charges, and damages whatever actor it hits.
class Axon_Project_Behaviour_Dash : public Axon_Project_Behaviour {
public:
    enum State {
        UNSET, HEADING_TOWARDS_TARGET, START_AIM, AIM, CHARGE, FINISH
    };
    Axon_Project_Behaviour_Dash(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Dash();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause();
    virtual void Unpause() {}
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual void Update(const float fTimeslice) {}
    // Creates the GetTo child that walks the NPC to a position.
    bool CreateGetToBehaviour(const Asura_Vector_3 &xActorPosition, const unsigned int uTargetGuid);

    State m_eState;                         // 0x1C
    float m_fMoveTimer;                     // 0x20
    float m_fTimeToTarget;                  // 0x24
    unsigned int m_uTargetThreatGuid;       // 0x28
    bool m_bResetStateTimer;                // 0x2C
};
typedef char AxonProjectBehaviourDashSize[sizeof(Axon_Project_Behaviour_Dash) == 48 ? 1 : -1];

#endif
