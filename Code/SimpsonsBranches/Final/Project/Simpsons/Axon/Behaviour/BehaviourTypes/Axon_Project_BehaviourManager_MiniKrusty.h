#ifndef AXON_PROJECT_BEHAVIOURMANAGER_MINIKRUSTY_H
#define AXON_PROJECT_BEHAVIOURMANAGER_MINIKRUSTY_H
#include "Axon_Project_Behaviour.h"

class Asura_Message;
class Asura_Vector_3;
class Simp_ServerEntity_Actor;
// Mini Krusty behaviour manager: guard, investigate, dash at target. Stops when dazed, turns to face an attacker
// while blocking, runs from Krusty when he gets close.
// 0x8021 = Krusty's NPC classification.
class Axon_Project_BehaviourManager_MiniKrusty : public Axon_Project_Behaviour {
public:
    enum State {
        UNSET, DAZED, GUARDING, INVESTIGATING, FOUND_TARGET, DASH_ATTACKING, DODGING, FLEEING, TARGET_NEAR_KRUSTY
    };

    Axon_Project_BehaviourManager_MiniKrusty(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_BehaviourManager_MiniKrusty();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause();
    virtual void Update(const float fTimeslice);
    virtual void ResetState();
    bool CheckVisionKnowledge();
    bool CheckHearingKnowledge();
    inline bool CheckTouchKnowledge();
    int ChooseAttackType(const Simp_ServerEntity_Actor *pxTargetActor, const Asura_Vector_3 &xToTarget,
                         const bool bCanMove, const bool bCanStationaryFire, const bool bMustChoose);
    bool RequestAttack(const int iAttackType);
    void ResetStateTo(const int iState);
    inline void SetState(const int iState);
    bool CreateFleeBehaviour(const Asura_Vector_3 &xFleeFrom);
    bool SwitchTarget(const Asura_Vector_3 &xKrustyPosition);

    State m_eState;                             // 0x1C
    float m_fStateTimer;                        // 0x20
    bool m_bLastTargetAttackingStatus;          // 0x24
    int m_iTargetSenseType;                     // 0x28 the sense that found the current target
    unsigned int m_uKrustyGuid;                 // 0x2C
};
typedef char AxonProjectBehaviourManagerMiniKrustySize[sizeof(Axon_Project_BehaviourManager_MiniKrusty) == 48 ? 1 : -1];

#endif
