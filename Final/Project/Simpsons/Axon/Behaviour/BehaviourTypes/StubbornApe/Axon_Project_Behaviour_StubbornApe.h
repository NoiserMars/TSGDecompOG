#ifndef AXON_PROJECT_BEHAVIOUR_STUBBORNAPE_H
#define AXON_PROJECT_BEHAVIOUR_STUBBORNAPE_H
#include "Axon_BehaviourViews.h"

class Axon_Knowledge;
// Stubborn Ape boss states.
enum StubbornApeState {
    SAS_UNSET,
    SAS_IDLE,
    SAS_GETTING_BARREL,
    SAS_GOT_BARREL,
    SAS_TAUNT,
    SAS_THROW,
    SAS_FLICKED,
    SAS_DESTROY_HOG,
    SAS_MAX
};
// Stubborn Ape boss behaviour. Goes to the barrels, picks one up, taunts, and throws it from its throwing point.
class Axon_Project_Behaviour_StubbornApe : public Axon_Project_Behaviour {
public:
    Axon_Project_Behaviour_StubbornApe(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_StubbornApe();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Update(const float fTimeslice);
    virtual void ResetState();
    bool UpdateGettingBarrel();
    unsigned int GetTarget();

    inline void SwitchToState(StubbornApeState eState);
    inline void PlayAnim(unsigned int uAnimHash, unsigned int uCodeAnimFlags);
    inline unsigned int ConvertMetaGuidToActualGuid(unsigned int uMetaGuid);
    inline Axon_Knowledge *GetTargetKnowledge(unsigned int uMetaGuid);

    unsigned int m_uApeThrowingPointGuid;           // 0x1C
    unsigned int m_uApeAtBarrelsGuid;               // 0x20
    StubbornApeState m_eState;                      // 0x24
    unsigned int m_uSubState;                       // 0x28
    bool m_bStateInitialised;                       // 0x2C
    float m_fInStateTimer;                          // 0x30
    float m_fThrowDelay;                            // 0x34
};
typedef char AxonProjectBehaviourStubbornApeSize[sizeof(Axon_Project_Behaviour_StubbornApe) == 56 ? 1 : -1];

#endif
