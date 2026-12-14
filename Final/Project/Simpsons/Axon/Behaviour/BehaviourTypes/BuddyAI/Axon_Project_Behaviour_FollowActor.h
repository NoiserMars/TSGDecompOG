#ifndef AXON_PROJECT_BEHAVIOUR_FOLLOWACTOR_H
#define AXON_PROJECT_BEHAVIOUR_FOLLOWACTOR_H
#include "Axon_BehaviourViews.h"
#include "Asura_Vector_3.h"
// Follows an actor, staying inside its distance bands (move closer / back off / stand still). After a failed
// move it waits until the actor has moved away from the failure spot.
class Axon_Project_Behaviour_FollowActor : public Axon_Project_Behaviour {
public:
    enum State {
        UNSET, MOVING_AWAY, MOVING_CLOSER, STANDING_STILL, MOVING_OUT_OF_THE_WAY, LAST_FOLLOW_ACTOR_STATE
    };
    Axon_Project_Behaviour_FollowActor(Axon_Project_Brain *pxBrain);
    Axon_Project_Behaviour_FollowActor(Axon_Project_Brain *pxBrain, const unsigned int uType);
    virtual ~Axon_Project_Behaviour_FollowActor();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Update(const float fTimeslice);
    virtual void ResetState();
    virtual void SwitchToState(const unsigned int uState);
    bool CreateMovementBehaviour(const int iBehaviourID, const Asura_Vector_3 &xActorPosition);

    State m_eState;                             // 0x1C
    float m_fStateTimer;                        // 0x20 time in the current state
    unsigned int m_uActorToFollowGuid;          // 0x24
    float m_fMaxDistanceSq;                     // 0x28
    float m_fGoodDistanceSq;                    // 0x2C
    float m_fMinDistanceSq;                     // 0x30
    float m_fWalkingBufferDistanceSq;           // 0x34
    bool m_bMovementFailed;                     // 0x38
    Asura_Vector_3 m_xFailedActorPosition;      // 0x3C the actor's position when the movement failed
};
typedef char AxonProjectBehaviourFollowActorSize[sizeof(Axon_Project_Behaviour_FollowActor) == 72 ? 1 : -1];

#endif
