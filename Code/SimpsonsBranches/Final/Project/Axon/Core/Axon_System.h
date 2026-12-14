#ifndef AXON_SYSTEM_H
#define AXON_SYSTEM_H
#include "Axon_NativeSupport.h"

#include "Axon_Project_Sound_Registry.h"
#include "Asura_Scheduler.h"
class Axon_Brain;
//-----------------------------------------------------------------------------
// Purpose: AI system. Owns the brains, the sound registry and the behaviour / knowledge update schedulers. The game
//          supplies the derived system.
//-----------------------------------------------------------------------------
class __declspec(novtable) Axon_System {
public:
    virtual ~Axon_System();
    virtual void InitialiseThis();
    virtual void UpdateThis();
    virtual void ShutdownThis();
    virtual void ResetThis();
    virtual void PostLoadInitialiseThis();
    virtual Axon_Sound_Registry *CreateSoundRegistry() = 0;
    virtual void DestroySoundRegistry(Axon_Sound_Registry *&);
    static void Initialise();
    static void Update();
    static void Shutdown();
    static void Reset();
    static void PostLoadInitialise();
    static Axon_System *Project_CreateAxonSystem();
    static Axon_System *s_pxAxonSystem;
    static Axon_Sound_Registry *s_pxSoundRegistry;
    static Asura_List<Axon_Brain> s_xBrainList;
    static Asura_Scheduler s_xBehaviourUpdateScheduler, s_xKnowledgeUpdateScheduler;
};
// The game's AI system; also answers whether the AI is in combat with the player.
class Axon_Project_System : public Axon_System {
public:
    Axon_Project_System() : m_fUpdateMobCentreTimer(0.0f) {}
    virtual ~Axon_Project_System() {}
protected:
    virtual void InitialiseThis();
    virtual void ShutdownThis();
    virtual void UpdateThis();
public:
    virtual Axon_Sound_Registry *CreateSoundRegistry();
    static bool IsEngagedInPlayerCombat();
    float m_fUpdateMobCentreTimer;
};
// Layout checks
typedef char AxonSystemSize[sizeof(Axon_System)==4?1:-1];
typedef char AxonProjectSystemSize[sizeof(Axon_Project_System)==8?1:-1];
typedef char AxonSchedulerRetailSize[sizeof(Asura_Scheduler)==72?1:-1];
typedef char AxonRegistryAllocationSize[sizeof(Axon_Project_Sound_Registry)==32?1:-1];
#endif
