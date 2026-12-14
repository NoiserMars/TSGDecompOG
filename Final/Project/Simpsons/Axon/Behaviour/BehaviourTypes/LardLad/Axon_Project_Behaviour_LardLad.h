#ifndef AXON_PROJECT_BEHAVIOUR_LARDLAD_H
#define AXON_PROJECT_BEHAVIOUR_LARDLAD_H
#include "Axon_Project_Behaviour.h"

class Asura_Vector_3;
class Axon_Knowledge;

//-----------------------------------------------------------------------------
// Purpose: Lard Lad boss behaviour. Guards a zone, attacks a target in range (stomp, laser), alerted by noise.
//          When stunned: opens a hatch, swaps zones, fires at the billboard. Walking is done by a get-to child.
//-----------------------------------------------------------------------------
class Axon_Project_Behaviour_LardLad : public Axon_Project_Behaviour {
public:
    enum LardLadState {
        LLS_UNSET, LLS_GUARDING, LLS_ATTACKING, LLS_ALERTED, LLS_FLAP_OPEN, LLS_SWAP_ZONES, LLS_FIRE_AT_BILLBOARD,
        SAS_MAX
    };
    Axon_Project_Behaviour_LardLad(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_LardLad();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause() {}
    virtual void Unpause() {}
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual void Update(const float fTimeslice) {}

    void UpdateStateGuarding(const float fTimeslice);
    void UpdateStateAttacking(const float fTimeslice);
    void UpdateStateAlerted(const float fTimeslice);
    void UpdateStateFlapOpen(const float fTimeslice);
    void UpdateStateSwapZones(const float fTimeslice);
    void UpdateStateFireAtBillboard(const float fTimeslice);
    void PlayAnim(unsigned int uAnimHash, unsigned int uCodeAnimFlags);
    bool HasAnimFinished();
    bool HasUseAnimMoveFinished();
    unsigned int ConvertMetaGuidToActualGuid(unsigned int uMetaGuid);
    Axon_Knowledge *GetTargetKnowledge(const unsigned int uMetaGuid, const bool bCheckHearing);
    unsigned int GetTarget();
    void SwitchToState(const LardLadState eState);
    bool CreateGetToBehaviour();
    bool GotoHere(unsigned int uGuid, bool bWalkDontRun);
    bool GotoHere(const Asura_Vector_3 &xPosition, bool bWalkDontRun);
    void Stop();
    bool ChooseTurnAnimNeeded(const Asura_Vector_3 &xTarget);

    LardLadState m_eState;                      // 0x1C
    unsigned int m_uSubState;                   // 0x20
    float m_fInStateTimer;                      // 0x24
    float m_fFireLaserTimer;                    // 0x28
    float m_fAttackRange;                       // 0x2C
    float m_fAttackRangeSquared;                // 0x30
    unsigned int m_uForcedTargetGuid;           // 0x34
    unsigned int m_uCurrentGuardPoint;          // 0x38
    unsigned int m_uPreviousGuardPoint;         // 0x3C
    Axon_Project_Behaviour *m_pxGetToBehaviour; // 0x40
    unsigned int m_uCurrentAnimHash;            // 0x44
};
typedef char AxonProjectBehaviourLardLadSize[sizeof(Axon_Project_Behaviour_LardLad) == 72 ? 1 : -1];

#endif
