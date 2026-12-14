#ifndef AXON_PROJECT_BEHAVIOUR_RANGED_H
#define AXON_PROJECT_BEHAVIOUR_RANGED_H
#include "Axon_Project_Behaviour_Strafe.h"

class Asura_Message;
// Ranged NPC. Keeps the closest threat inside the weapon's distance band (get-to child to close in, flee child
// to back off), aims at it, fires on a timer once facing it with clear LOS. Strafes between shots when it can.
class Axon_Project_Behaviour_Ranged : public Axon_Project_Behaviour_Strafe {
public:
    enum State {
        UNSET, HEADING_TOWARDS_TARGET, HEADING_AWAY_FROM_TARGET, ATTACKING, FIRING
    };

    Axon_Project_Behaviour_Ranged(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Ranged();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause();
    virtual void Unpause();
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual void Update(const float fTimeslice);
    virtual void ResetState();
    inline void SwitchToState(const State eState);

    State m_eState;                             // 0x20
    float m_fStateTimer;                        // 0x24
    float m_fFireTimer;                         // 0x28
    float m_fMinWeaponDistanceSq;               // 0x2C
    float m_fMaxWeaponDistanceSq;               // 0x30
    float m_fRecentlySwitchedTimer;             // 0x34
    bool m_bRecentlySwitchedTarget;             // 0x38
    unsigned int m_uTargetThreatGuid;           // 0x3C starts at 999
};
typedef char AxonProjectBehaviourRangedSize[sizeof(Axon_Project_Behaviour_Ranged) == 64 ? 1 : -1];

#endif
