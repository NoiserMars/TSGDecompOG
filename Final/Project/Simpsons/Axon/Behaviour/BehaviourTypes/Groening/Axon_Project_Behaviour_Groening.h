#ifndef AXON_BEHAVIOUR_GROENING_H
#define AXON_BEHAVIOUR_GROENING_H
#include "Axon_BehaviourViews.h"
class Axon_Project_Behaviour_Groening : public Axon_Project_Behaviour {
public:
    Axon_Project_Behaviour_Groening(Axon_Project_Brain *brain);
    virtual ~Axon_Project_Behaviour_Groening();
    virtual bool HandleMessage(const Asura_Message *message);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void PerFrameUpdate(float timeSlice);
    virtual void Update(float) {}
    virtual void Unpause() {}
    virtual void Pause() {}
    enum GroeningState { MGS_UNSET, MGS_MAX };
    GroeningState m_eState;
    unsigned int m_uSubState;
    float m_fInStateTimer;
};
typedef char GroeningBehaviourSize[sizeof(Axon_Project_Behaviour_Groening)==40?1:-1];
#endif
