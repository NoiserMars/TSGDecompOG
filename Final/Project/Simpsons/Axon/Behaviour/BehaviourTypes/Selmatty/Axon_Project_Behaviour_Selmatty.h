#ifndef AXON_PROJECT_BEHAVIOUR_SELMATTY_H
#define AXON_PROJECT_BEHAVIOUR_SELMATTY_H
#include "Axon_BehaviourViews.h"
// Selmatty Dragon boss behaviour: flame a target, look around, wait, lay an egg, back to its gamescene. The game
// can force a target on it for a while.
class Axon_Project_Behaviour_Selmatty : public Axon_Project_Behaviour {
public:
    enum SelmattyState {
        SMS_UNSET,
        SMS_FLAME_TARGET_START,
        SMS_FLAME_TARGET_FIRE1,
        SMS_FLAME_TARGET_FIRE2,
        SMS_FLAME_TARGET_WAIT,
        SMS_LOOK_AROUND,
        SMS_WAIT_FOR_A_BIT,
        SMS_LAY_AN_EGG,
        SMS_BACK_TO_GAMESCENE,
        SMS_MAX
    };

    Axon_Project_Behaviour_Selmatty(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Selmatty();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause() {}
    virtual void Unpause() {}
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual void Update(const float fTimeslice) {}
    virtual void ResetState();

    unsigned int GetPlayerTarget();
    inline void SwitchToState(SelmattyState eState);
    inline void PlayAnim(unsigned int uAnimHash, unsigned int uCodeAnimFlags);
    inline unsigned int ConvertMetaGuidToActualGuid(unsigned int uMetaGuid);

    SelmattyState m_eState;                         // 0x1C
    unsigned int m_uSubState;                       // 0x20
    float m_fInStateTimer;                          // 0x24
    unsigned int m_uForcedTargetGuid;               // 0x28 999 when none
    float m_fForcedTargetTime;                      // 0x2C
    bool m_bTargetIsPlayer;                         // 0x30
};
typedef char AxonProjectBehaviourSelmattySize[sizeof(Axon_Project_Behaviour_Selmatty) == 52 ? 1 : -1];
typedef char AxonProjectBehaviourSelmattyTarget[(unsigned)&((Axon_Project_Behaviour_Selmatty *)0)->m_uForcedTargetGuid == 40 ? 1 : -1];

#endif
