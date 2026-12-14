#ifndef AXON_BEHAVIOUR_EAT_H
#define AXON_BEHAVIOUR_EAT_H
#include "Axon_BehaviourViews.h"
class Axon_Project_Behaviour_Eat : public Axon_Project_Behaviour {
public:
    Axon_Project_Behaviour_Eat(Axon_Project_Brain *brain);
    virtual ~Axon_Project_Behaviour_Eat();
    virtual bool HandleMessage(const Asura_Message *message);
    virtual void Deactivate();
    virtual void PerFrameUpdate(float) {}
    virtual void Unpause() {}
    virtual void Pause() {}
    virtual void Update(float fTimeslice);
    float m_fTimer;
    unsigned int m_uGuidOfPickupObject;
};
typedef char EatBehaviourSize[sizeof(Axon_Project_Behaviour_Eat)==36?1:-1];
#endif
