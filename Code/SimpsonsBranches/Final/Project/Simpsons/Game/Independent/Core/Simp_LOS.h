#ifndef SIMP_LOS_H
#define SIMP_LOS_H

#include "Asura_LOS.h"

// LOS tests. Environment first, then physics objects, lifts, see-saws and actors in various combinations. All
// tests return the one shared result, which names the entity hit.
class Simp_LOS {
public:
    static Asura_LOS_OutputData *TestAgainstPhysicsObjectsLiftsSeeSawsAndActors(const Asura_LOS_InputData *pxInputData);
    static Asura_LOS_OutputData *TestAgainstEnvironmentAndStatics(const Asura_LOS_InputData *pxInputData);
    static Asura_LOS_OutputData *TestAgainstEverythingExceptActors(const Asura_LOS_InputData *pxInputData);
    static Asura_LOS_OutputData *TestAgainstEverythingExceptActorsAndAwakeHobObjects(const Asura_LOS_InputData *pxInputData);

    static Asura_LOS_OutputData s_xOutputData;   // the result of the last test
};

#endif
