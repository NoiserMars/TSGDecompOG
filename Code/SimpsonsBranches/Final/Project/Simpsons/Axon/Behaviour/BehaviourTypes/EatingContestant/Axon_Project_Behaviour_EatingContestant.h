#ifndef AXON_PROJECT_BEHAVIOUR_EATINGCONTESTANT_H
#define AXON_PROJECT_BEHAVIOUR_EATINGCONTESTANT_H
#include "Axon_BehaviourViews.h"
// Around the World in 80 Bites contestant AI: fight, eat or search for food. Reacts to the other contestants'
// dialogue, rate-limited by a set delay.
class Axon_Project_Behaviour_EatingContestant : public Axon_Project_Behaviour {
public:
    enum State {
        UNSET, COMBAT, EATING, SEARCHINGFOR_FOOD
    };
    Axon_Project_Behaviour_EatingContestant(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_EatingContestant();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Deactivate();
    virtual void Pause();
    virtual void Update(const float fTimeslice);
    virtual void ResetState();

    static float m_fReactToOtherContestantsDialogueRepeatDelay;   // 5 seconds

    State m_eState;                             // 0x1C
    float m_fOutOfCombatTimer;                  // 0x20
    float m_fStateTimer;                        // 0x24
    float m_fDialogueLastSpokenTime;            // 0x28
    bool m_bTargetWasMeleeAttacking;            // 0x2C true if the target was melee attacking last update
};
typedef char AxonProjectBehaviourEatingContestantSize[sizeof(Axon_Project_Behaviour_EatingContestant) == 48 ? 1 : -1];

#endif
