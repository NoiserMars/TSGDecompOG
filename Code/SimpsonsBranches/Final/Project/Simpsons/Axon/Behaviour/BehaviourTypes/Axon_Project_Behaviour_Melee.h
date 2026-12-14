#ifndef AXON_PROJECT_BEHAVIOUR_MELEE_H
#define AXON_PROJECT_BEHAVIOUR_MELEE_H
#include "Axon_Project_Behaviour_Strafe.h"
// Melee attacker. Heads for its target, punches once when in range and facing it, strafes around it between
// attacks.
class Axon_Project_Behaviour_Melee : public Axon_Project_Behaviour_Strafe {
public:
    enum State { UNSET, HEADING_TOWARDS_TARGET, MELEEING, STRAFING };

    Axon_Project_Behaviour_Melee(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Melee();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause();
    virtual void Unpause() {}
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual void Update(const float fTimeslice);
    virtual void ResetState();
    void SwitchToState(unsigned int uState);

    State m_eState;                         // 0x20
    union {
        unsigned int m_uFlags;              // 0x24
        struct {
            unsigned int m_bIsAttacking : 1;
            unsigned int SpareBits_MeleeFlags : 31;
        };
    };
    float m_fMeleeTimer;                    // 0x28
    float m_fStateTimer;                    // 0x2C
    float m_fAttackingTimer;                // 0x30
    float m_fMeleeRangeSq;                  // 0x34
    float m_fRecentlySwitchedTimer;         // 0x38
    bool m_bRecentlySwitchedTarget;         // 0x3C
    unsigned int m_uTargetThreatGuid;       // 0x40 starts at 999

    static bool s_bHomerOrBartSeenMiniKrusties;
};
typedef char AxonProjectBehaviourMeleeSize[sizeof(Axon_Project_Behaviour_Melee) == 68 ? 1 : -1];

#endif
