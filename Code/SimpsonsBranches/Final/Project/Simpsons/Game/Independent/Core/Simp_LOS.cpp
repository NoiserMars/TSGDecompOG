// Game LOS tests. Engine environment test first, then entities from some lists can shorten the ray: physics
// objects (static ones only for the environment-and-statics test), lifts, see-saws, actors. Skips entities flagged
// to be ignored by LOS, or whose physics object is ignored. The awake-Hand-of-Buddha test also skips objects Lisa
// can pick up while they're awake.
// All tests return the same shared result.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_LOS.h"
#include "Simp_ServerEntity_PhysicsObject.h"
#include "Simp_ServerEntity_Lift.h"
#include "Simp_ServerEntity_SeeSaw.h"
#include "Simp_ServerEntity_Actor.h"
#include "Asura_Physics_Object.h"
#include "Asura_HashedList.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_LOS_OutputData Simp_LOS::s_xOutputData;

Asura_LOS_OutputData *Simp_LOS::TestAgainstEnvironmentAndStatics(const Asura_LOS_InputData *pxInputData)
{
    s_xOutputData = *Asura_LOS::TestAgainstEnvironment(pxInputData);

    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_PhysicsObject> xIt(&Simp_ServerEntity_PhysicsObject::s_xList);
         !xIt.Done(); xIt.Next()) {
        const Simp_ServerEntity_PhysicsObject *pxObject = xIt.GetCurrent();
        if (!pxObject->IsIgnoreForLOS() && !pxObject->IsPhysicsObjectIgnored() && pxObject->IsStatic())
            pxObject->LOSTest(pxInputData, &s_xOutputData);
    }
    return &s_xOutputData;
}

Asura_LOS_OutputData *Simp_LOS::TestAgainstEverythingExceptActors(const Asura_LOS_InputData *pxInputData)
{
    s_xOutputData = *Asura_LOS::TestAgainstEnvironment(pxInputData);

    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_PhysicsObject> xIt(&Simp_ServerEntity_PhysicsObject::s_xList);
         !xIt.Done(); xIt.Next()) {
        const Simp_ServerEntity_PhysicsObject *pxObject = xIt.GetCurrent();
        if (!pxObject->IsIgnoreForLOS() && !pxObject->IsPhysicsObjectIgnored())
            pxObject->LOSTest(pxInputData, &s_xOutputData);
    }
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Lift> xIt(&Simp_ServerEntity_Lift::s_xList); !xIt.Done();
         xIt.Next()) {
        const Simp_ServerEntity_Lift *pxLift = xIt.GetCurrent();
        if (!pxLift->IsIgnoreForLOS() && !pxLift->IsPhysicsObjectIgnored())
            pxLift->LOSTest(pxInputData, &s_xOutputData);
    }
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_SeeSaw> xIt(&Simp_ServerEntity_SeeSaw::s_xList); !xIt.Done();
         xIt.Next()) {
        const Simp_ServerEntity_SeeSaw *pxSeeSaw = xIt.GetCurrent();
        if (!pxSeeSaw->IsIgnoreForLOS() && !pxSeeSaw->IsPhysicsObjectIgnored())
            pxSeeSaw->LOSTest(pxInputData, &s_xOutputData);
    }
    return &s_xOutputData;
}

Asura_LOS_OutputData *Simp_LOS::TestAgainstEverythingExceptActorsAndAwakeHobObjects(const Asura_LOS_InputData *pxInputData)
{
    s_xOutputData = *Asura_LOS::TestAgainstEnvironment(pxInputData);

    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_PhysicsObject> xIt(&Simp_ServerEntity_PhysicsObject::s_xList);
         !xIt.Done(); xIt.Next()) {
        const Simp_ServerEntity_PhysicsObject *pxObject = xIt.GetCurrent();
        if (!pxObject->IsIgnoreForLOS() && !pxObject->IsPhysicsObjectIgnored()) {
            if (!pxObject->m_bCanBePickedUpByHandOfBuddha || !pxObject->GetPhysicsObject() ||
                pxObject->GetPhysicsObject()->IsAsleep())
                pxObject->LOSTest(pxInputData, &s_xOutputData);
        }
    }
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Lift> xIt(&Simp_ServerEntity_Lift::s_xList); !xIt.Done();
         xIt.Next()) {
        const Simp_ServerEntity_Lift *pxLift = xIt.GetCurrent();
        if (!pxLift->IsIgnoreForLOS() && !pxLift->IsPhysicsObjectIgnored())
            pxLift->LOSTest(pxInputData, &s_xOutputData);
    }
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_SeeSaw> xIt(&Simp_ServerEntity_SeeSaw::s_xList); !xIt.Done();
         xIt.Next()) {
        const Simp_ServerEntity_SeeSaw *pxSeeSaw = xIt.GetCurrent();
        if (!pxSeeSaw->IsIgnoreForLOS() && !pxSeeSaw->IsPhysicsObjectIgnored())
            pxSeeSaw->LOSTest(pxInputData, &s_xOutputData);
    }
    return &s_xOutputData;
}

Asura_LOS_OutputData *Simp_LOS::TestAgainstPhysicsObjectsLiftsSeeSawsAndActors(const Asura_LOS_InputData *pxInputData)
{
    s_xOutputData = *Asura_LOS::TestAgainstEnvironment(pxInputData);

    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_PhysicsObject> xIt(&Simp_ServerEntity_PhysicsObject::s_xList);
         !xIt.Done(); xIt.Next()) {
        const Simp_ServerEntity_PhysicsObject *pxObject = xIt.GetCurrent();
        if (!pxObject->IsIgnoreForLOS() && !pxObject->IsPhysicsObjectIgnored())
            pxObject->LOSTest(pxInputData, &s_xOutputData);
    }
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Lift> xIt(&Simp_ServerEntity_Lift::s_xList); !xIt.Done();
         xIt.Next()) {
        const Simp_ServerEntity_Lift *pxLift = xIt.GetCurrent();
        if (!pxLift->IsIgnoreForLOS() && !pxLift->IsPhysicsObjectIgnored())
            pxLift->LOSTest(pxInputData, &s_xOutputData);
    }
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_SeeSaw> xIt(&Simp_ServerEntity_SeeSaw::s_xList); !xIt.Done();
         xIt.Next()) {
        const Simp_ServerEntity_SeeSaw *pxSeeSaw = xIt.GetCurrent();
        if (!pxSeeSaw->IsIgnoreForLOS() && !pxSeeSaw->IsPhysicsObjectIgnored())
            pxSeeSaw->LOSTest(pxInputData, &s_xOutputData);
    }
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Actor> xIt(&Simp_ServerEntity_Actor::s_xList); !xIt.Done();
         xIt.Next()) {
        const Simp_ServerEntity_Actor *pxActor = xIt.GetCurrent();
        if (!pxActor->IsIgnoreForLOS() && !pxActor->IsPhysicsObjectIgnored())
            pxActor->LOSTest(pxInputData, &s_xOutputData);
    }
    return &s_xOutputData;
}
