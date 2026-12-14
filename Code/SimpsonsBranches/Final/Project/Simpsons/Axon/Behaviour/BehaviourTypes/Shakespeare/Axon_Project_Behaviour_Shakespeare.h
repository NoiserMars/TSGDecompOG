#ifndef AXON_PROJECT_BEHAVIOUR_SHAKESPEARE_H
#define AXON_PROJECT_BEHAVIOUR_SHAKESPEARE_H
#include "Axon_BehaviourViews.h"

class Axon_Knowledge;
// Shakespeare boss behaviour. Draws its weapon, fires, waits, then goes back to its gamescene.
class Axon_Project_Behaviour_Shakespeare : public Axon_Project_Behaviour {
public:
    enum ShakespeareState {
        WSS_UNSET,
        WSS_DRAW_WEAPON,
        WSS_FIRE_WEAPON,
        WSS_WAIT_FOR_A_BIT,
        WSS_SWAP_WEAPON,
        WSS_BACK_TO_GAMESCENE,
        WSS_MAX
    };

    Axon_Project_Behaviour_Shakespeare(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_Shakespeare();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause() {}
    virtual void Unpause() {}
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual void Update(const float fTimeslice) {}

    inline void SwitchToState(ShakespeareState eState);
    inline void PlayAnim(unsigned int uAnimHash, unsigned int uCodeAnimFlags);
    inline bool HasAnimFinished();
    inline unsigned int ConvertMetaGuidToActualGuid(unsigned int uMetaGuid);
    inline Axon_Knowledge *GetTargetKnowledge(unsigned int uMetaGuid);
    inline unsigned int GetPlayerTarget();

    ShakespeareState m_eState;                      // 0x1C
    unsigned int m_uSubState;                       // 0x20
    float m_fInStateTimer;                          // 0x24
    unsigned int m_uCurrentTargetGuid;              // 0x28
    float m_fStayInBehaviourTime;                   // 0x2C
    int m_iAnimStartTimeout;                        // 0x30
    int m_iCurrentWeapon;                // 0x34 0 or 1, picks which draw and fire animations to use

    static unsigned int s_uAttacksFired;
};
typedef char AxonProjectBehaviourShakespeareSize[sizeof(Axon_Project_Behaviour_Shakespeare) == 56 ? 1 : -1];

#endif
