#ifndef AXON_PROJECT_BEHAVIOURMANAGER_GRUNT_H
#define AXON_PROJECT_BEHAVIOURMANAGER_GRUNT_H
#include "Axon_Project_Behaviour.h"
#include "Asura_Vector_3.h"

class Asura_Message;
class Simp_ServerEntity_Actor;
//-----------------------------------------------------------------------------
// Purpose: Grunt behaviour manager. Guard, investigate threats, attack by range (melee, dash, berserk, ranged).
//          Dodges, blocks melee, stops while dazed/stunned. Losing its target near a threat it can't reach makes
//          it ignore threats close to that spot.
//-----------------------------------------------------------------------------
class Axon_Project_BehaviourManager_Grunt : public Axon_Project_Behaviour {
public:
    enum State {
        UNSET, DAZED, GUARDING, INVESTIGATING, FOUND_TARGET, MELEEING, DASH_ATTACKING, BERSERK_ATTACKING,
        RANGE_ATTACKING, DODGING, STUNNED
    };

    Axon_Project_BehaviourManager_Grunt(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_BehaviourManager_Grunt();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Deactivate();
    virtual void Pause();
    virtual void Update(const float fTimeslice);
    virtual void ResetState();
    bool CheckVisionKnowledge();
    bool CheckHearingKnowledge();
    inline bool CheckTouchKnowledge();
    bool CheckNearbyThreats();
    int ChooseAttackType(const Simp_ServerEntity_Actor *pxTargetActor, const Asura_Vector_3 &xToTarget,
                         const bool bCanMove, const bool bCanStationaryFire, const bool bMustChoose);
    bool IsDashAttackValidHere(const Simp_ServerEntity_Actor *pxMe, const Simp_ServerEntity_Actor *pxTargetActor,
                               bool &bChecked, bool &bValid) const;
    bool IsBerserkAttackValidHere(const Simp_ServerEntity_Actor *pxMe, const Simp_ServerEntity_Actor *pxTargetActor,
                                  bool &bChecked, bool &bValid) const;
    bool RequestAttack(const int iAttackType);
    void ResetStateTo(const int iTargetState);
    inline void SetState(const int iState);

    State m_eState;                                     // 0x1C
    float m_fStateTimer;                                // 0x20
    bool m_bLastTargetAttackingStatus;                  // 0x24
    Asura_Vector_3 m_xIgnoredThreatPosition;    // 0x28 where an attack last failed. Threats near it get ignored
    int m_iTargetSenseType;                             // 0x34 the sense that found the current target
};
typedef char AxonProjectBehaviourManagerGruntSize[sizeof(Axon_Project_BehaviourManager_Grunt) == 56 ? 1 : -1];

#endif
