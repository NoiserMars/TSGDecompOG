#ifndef AXON_PROJECT_BEHAVIOUR_SEARCHFOR_FOOD_H
#define AXON_PROJECT_BEHAVIOUR_SEARCHFOR_FOOD_H
#include "Axon_BehaviourViews.h"
// Looks for a food pickup and heads for it.
class Axon_Project_Behaviour_SearchFor_Food : public Axon_Project_Behaviour {
public:
    Axon_Project_Behaviour_SearchFor_Food(Axon_Project_Brain *pxBrain);
    virtual ~Axon_Project_Behaviour_SearchFor_Food();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void PerFrameUpdate(const float fTimeslice) {}
    virtual void Update(const float fTimeslice);
    Simp_ServerEntity_PickupObject *m_pxCurrentPickupObject;   // 0x1C the food pickup being sought
};
typedef char SearchForFoodBehaviourSize[sizeof(Axon_Project_Behaviour_SearchFor_Food) == 32 ? 1 : -1];
#endif
