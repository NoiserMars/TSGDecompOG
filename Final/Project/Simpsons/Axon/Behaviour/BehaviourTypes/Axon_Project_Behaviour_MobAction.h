#ifndef AXON_PROJECT_BEHAVIOUR_MOBACTION_H
#define AXON_PROJECT_BEHAVIOUR_MOBACTION_H
#include "Axon_Project_Behaviour_Shared.h"

// Mob member action. Target is an actor (attacked) or a destructible object, where it attacks, builds, repairs
// or waits at one of the object's mob attractors.
class Axon_Project_Behaviour_MobAction : public Axon_Project_Behaviour {
public:
    enum State {
        UNSET, HEADING_TOWARDS_TARGET, ATTACKING_ACTOR, ATTACKING_OBJECT, BUILDING_OBJECT, REPAIRING_OBJECT,
        WAIT_AT_OBJECT
    };
    Axon_Project_Behaviour_MobAction(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_MobAction();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause();
    virtual void Unpause() {}
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual void Update(const float fTimeslice) {}
    virtual void ResetState();
    // Takes the closest threat the touch sense knows about as the new target.
    void CheckTouchKnowledge();
    bool CreateGetToBehaviour(const Asura_Vector_3 &xPosition, bool bCallActivate);
    void SwitchToState(unsigned int uState);
    void SetTargetGuid(const unsigned int uTargetGuid);

    State m_eState;                             // 0x1C
    float m_fStateTimer;                        // 0x20
    unsigned int m_uTargetGuid;                 // 0x24
    float m_fActionTimer;                       // 0x28
    float m_fRecentlySwitchedTimer;             // 0x2C
    float m_fLineOfSightTestTimer;              // 0x30
    union {
        unsigned int m_uMobActionFlags;         // 0x34
        struct {
            unsigned int m_bAttackingNonActor:1, m_bAtTargetPosition:1, m_bRecentlySwitchedTarget:1,
                m_bClearLineOfSightToTarget:1, SpareBits_MobActionFlags:28;
        };
    };
};
typedef char AxonProjectBehaviourMobActionSize[sizeof(Axon_Project_Behaviour_MobAction) == 56 ? 1 : -1];

// Mob member's route to its target. Same as the shared get-to, except the route starts from a waypoint the
// member's box fits in, and for a ranged mob ends where the target is in range.
class Axon_Project_Behaviour_MobGetTo : public Axon_Project_Behaviour_Shared_GetToPosition {
public:
    Axon_Project_Behaviour_MobGetTo(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_MobGetTo();
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Update(const float fTimeslice);
    virtual bool SetRoute();
    virtual void MoveAlongRoute(const float fTimeslice);
};

#endif
