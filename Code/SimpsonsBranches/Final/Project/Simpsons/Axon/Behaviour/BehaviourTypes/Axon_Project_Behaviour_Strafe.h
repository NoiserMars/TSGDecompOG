#ifndef AXON_PROJECT_BEHAVIOUR_STRAFE_H
#define AXON_PROJECT_BEHAVIOUR_STRAFE_H
#include "Axon_BehaviourViews.h"
// Base for behaviours that strafe around a target (melee or ranged) using child movement behaviours.
class Axon_Project_Behaviour_Strafe : public Axon_Project_Behaviour {
public:
    Axon_Project_Behaviour_Strafe(Axon_Project_Brain *pxBrain, unsigned int uType);
    virtual ~Axon_Project_Behaviour_Strafe();
    virtual void Deactivate();
    virtual void Pause();
    void StrafePerFrameUpdate(float fTimeslice, unsigned int uTargetGuid, bool bMelee);
    void StrafeControlMelee();
    bool StrafeStartMoveMelee(int iDirection, const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xTarget, float fParam3,
                              float fParam4);
    void StrafeControlRanged(const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xTarget, float fTimeslice);
    void StrafeStartMoveRanged(int iDirection, const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xTarget, float fParam3,
                               float fParam4);
    bool StrafeAbort();
    bool CreateMovementBehaviour(unsigned int uType, const Asura_Vector_3 &xDestination, unsigned int uTargetGuid,
                                 float fRange);
    bool DestroyChildBehaviours(bool bDeactivate);

    float m_fTimeWithoutMovement;                 // 0x1C
};
typedef char AxonProjectBehaviourStrafeSize[sizeof(Axon_Project_Behaviour_Strafe) == 32 ? 1 : -1];

#endif
