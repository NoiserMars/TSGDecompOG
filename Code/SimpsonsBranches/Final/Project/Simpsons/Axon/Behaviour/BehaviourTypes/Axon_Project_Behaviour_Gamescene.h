#ifndef AXON_PROJECT_BEHAVIOUR_GAMESCENE_H
#define AXON_PROJECT_BEHAVIOUR_GAMESCENE_H
#include "Axon_Behaviour_Gamescene.h"
#include "Axon_Project_Brain.h"

// Game-side gamescene behaviour. Moves/turns the brain's actor, senses threats via the brain's knowledge. Faces
// the node before leaving it, looks at a chosen entity while at a node; a ranged NPC can fire at a threat it's
// facing.
class Axon_Project_Behaviour_Gamescene : public Axon_Behaviour_Gamescene {
public:
    friend class Axon_Project_Brain;
    Axon_Project_Behaviour_Gamescene(Axon_Project_Brain *pxProjectBrain);
    virtual ~Axon_Project_Behaviour_Gamescene();
protected:
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Unpause();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update(const float fTimeslice);
    virtual void PerFrameUpdate(const float fTimeslice);
    virtual Axon_Behaviour *CreateGetToBehaviour(const Axon_Behaviour_Gamescene::GetToBehaviourParams &xParams);
    virtual void DestroyGetToBehaviour(Axon_Behaviour *pxBehaviour);
    virtual void GetOwnerPosition(Asura_Vector_3 &xPosition) const;
    virtual bool SetOwnerPosition(const Asura_Vector_3 &xPosition, bool bTestDynamics);
    virtual void GetOwnerOrientation(Asura_Matrix_3x3 &xOrientation) const;
    virtual void SetOwnerOrientation(const Asura_Matrix_3x3 &xOrientation, const unsigned int uFlags);
    virtual void GetOwnerAnimationVelocity(Asura_Vector_3 &xVelocity) const;
    virtual bool HasSpottedEnemy() const;
    virtual void SetCrouched(bool bCrouched);
    virtual void SetCoverAnimState(Axon_Behaviour_Gamescene::AXON_COVER_ANIMATION eAnimation);
    virtual void SetOwnerPhysicsForGamescene();
    virtual void ResetOwnerPhysicsAfterGamescene();
    virtual void MakeFootStepSoundForAI();
    virtual bool GetEnemyPosition(Asura_Vector_3 &xPosition) const;
    virtual float GetDistanceToActor(const unsigned int uGuid);
    virtual void DisableNPCCollisions(const bool bDisable);
    virtual void ResetNPCCollisionsAfterGamescene();
    virtual void UpdateExitConditions();
    // True if the actor's collision box, moved to a position, stays clear of every other active actor.
    bool TestDynamicsPosition(const Asura_Vector_3 &xPosition) const;
    // Records the threat and makes it the brain's target.
    void SetThreatGuid(unsigned int uGuid) const
    {
        m_uThreatGuid = uGuid;
        m_pxProjectBrain->m_uCurrentTargetGuid = uGuid;
    }

    Axon_Project_Brain *m_pxProjectBrain;               // 0xFC
    mutable unsigned int m_uThreatGuid;                 // 0x100 the threat being watched (999 for none)
    unsigned int m_uLookAtGuid;                         // 0x104 the entity to face while at a node (999 for none)
    float m_fThreatFacingTimer;                         // 0x108 time spent facing the threat
    bool m_bPathBlocked;                                // 0x10C
    bool m_bTurningToNode;                              // 0x10D turning to face the node before leaving it
};
typedef char AxonProjectBehaviourGamesceneSize[sizeof(Axon_Project_Behaviour_Gamescene) == 0x110 ? 1 : -1];

#endif
