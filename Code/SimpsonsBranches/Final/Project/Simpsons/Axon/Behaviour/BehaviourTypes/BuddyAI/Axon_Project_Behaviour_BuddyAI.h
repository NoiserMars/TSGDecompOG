#ifndef AXON_PROJECT_BEHAVIOUR_BUDDYAI_H
#define AXON_PROJECT_BEHAVIOUR_BUDDYAI_H
#include "Axon_Project_Behaviour.h"

class Asura_Message;
class Asura_Vector_3;
class Axon_Knowledge;
class Simp_ServerEntity_Player;
// Buddy AI: follow-actor child on the player, fights threats near the player (melee, or ranged with clear LOS),
// dodges, does nothing while dazed.
class Axon_Project_Behaviour_BuddyAI : public Axon_Project_Behaviour {
public:
    enum State {
        UNSET, DAZED, FOLLOWING, MELEEING, RANGE_ATTACKING, DODGING
    };

    Axon_Project_Behaviour_BuddyAI(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_BuddyAI();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause();
    virtual void Unpause() {}
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual void Update(const float fTimeslice);
    virtual void ResetState();
    bool CanEnterCombat(const Simp_ServerEntity_Player *const pxPlayer, const Axon_Knowledge *&pxTargetThreatKnowledge) const;
    bool CreateFollowPlayerBehaviour(const Simp_ServerEntity_Player *const pxPlayer);
    inline bool HasLineOfSight(const Asura_Vector_3 &xTargetPosition) const;
    inline void SetState(const State eState);

    State m_eState;                             // 0x1C
    float m_fStateTimer;                        // 0x20
    float m_fMinRangedDistanceSq;               // 0x24
    float m_fMaxRangedDistanceSq;               // 0x28
};
typedef char AxonProjectBehaviourBuddyAISize[sizeof(Axon_Project_Behaviour_BuddyAI) == 44 ? 1 : -1];

#endif
