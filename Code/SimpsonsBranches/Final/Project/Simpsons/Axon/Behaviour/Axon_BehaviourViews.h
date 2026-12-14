#ifndef AXON_BEHAVIOUR_VIEWS_H
#define AXON_BEHAVIOUR_VIEWS_H
// Forwards to Axon_Project_Behaviour.h and the actor / pickup headers the behaviours use; kept for existing
// include paths.
#include "Axon_Project_Behaviour.h"
#include "Axon_ActorViews.h"
#include "Axon_PickupViews.h"
// Layout checks
typedef char AxonBehaviourSize[sizeof(Axon_Behaviour)==24?1:-1];
typedef char AxonProjectBehaviourSize[sizeof(Axon_Project_Behaviour)==28?1:-1];
#endif
