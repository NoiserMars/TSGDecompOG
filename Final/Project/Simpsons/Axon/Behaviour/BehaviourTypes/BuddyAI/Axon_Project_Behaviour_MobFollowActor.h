#ifndef AXON_PROJECT_BEHAVIOUR_MOBFOLLOWACTOR_H
#define AXON_PROJECT_BEHAVIOUR_MOBFOLLOWACTOR_H
#include "Axon_Project_Behaviour_FollowActor.h"

// Mob member follow. Randomised distance bands, keeps out of the players' way. Wanders back towards the mob
// centre if it's been standing still away from it. Plays its dialogue when Marge comes close.
class Axon_Project_Behaviour_MobFollowActor : public Axon_Project_Behaviour_FollowActor {
public:
    enum State {
        UNSET = LAST_FOLLOW_ACTOR_STATE,
        WALKING_TO_MOB_CENTRE
    };
    Axon_Project_Behaviour_MobFollowActor(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_MobFollowActor();
    virtual void ResetState();
    virtual void PerFrameUpdate(float fTimeslice);
    virtual void Update(float fTimeslice);
    bool WalkToMobCentre();
    // Ends the walk to the mob centre and destroys its movement behaviour.
    void StopWalkingToMobCentre();

    static float s_fDialogueMobFollowTriggerRange;
    static float s_fDialogueMobFollowUntriggerRange;

    State m_eMobState;                                  // 0x48
    float m_fIdealDistanceFromMobCentre;                // 0x4C squared
    float m_fWalkingToMobCentreTimer;                   // 0x50
    Asura_Vector_3 m_xMobCentreWeAreHeadingTo;          // 0x54
    Axon_Behaviour *m_pxWalkToMobCentreBehaviour;       // 0x60
    bool m_bDialogueTriggered;                          // 0x64
    bool m_bWalkToMobCentreFailed;                      // 0x65
    Asura_Vector_3 m_xFailedMobCentre;                  // 0x68 mob centre the last walk couldn't be started to
};
typedef char AxonProjectBehaviourMobFollowActorSize[sizeof(Axon_Project_Behaviour_MobFollowActor) == 116 ? 1 : -1];

#endif
