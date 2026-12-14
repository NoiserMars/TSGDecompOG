#ifndef AXON_BEHAVIOUR_MANAGER_H
#define AXON_BEHAVIOUR_MANAGER_H

// Behaviour managers. Run a list of child behaviour types in sequence, one of them, at random or all at once;
// each reads its list from the create-manager message.
#include "Axon_Behaviour.h"

class Axon_Brain;
// Create-manager message: type, behaviour types to run, loop count, run-once flag.
class Axon_Msg_Create_Manager_Behaviour {
public:
    unsigned int m_uVersion;                // 0x00
    int m_iOperationMode;                       // 0x04 the manager type to create (1..4)
    int m_iNumBehaviours;                       // 0x08
    unsigned int *m_puBehaviourTypes;           // 0x0C
    int m_iNumLoops;                            // 0x10
    bool m_bOnceOnlyExecution;                  // 0x14
};

// Runs its behaviour types in sequence, looping a set number of times.
class Axon_Behaviour_Manager_Sequential : public Axon_Behaviour {
public:
    Axon_Behaviour_Manager_Sequential(Axon_Brain *pxBrain);
    virtual ~Axon_Behaviour_Manager_Sequential();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause() {}
    virtual void Unpause() {}
    virtual void PerFrameUpdate(float fTimeslice) {}
    virtual void Update(const float fTimeslice);

public:
    Axon_Brain *m_pxBrain;                  // 0x18
protected:
    int m_iNumBehaviours;                   // 0x1C
    unsigned int *m_puBehaviourTypes;       // 0x20
    int m_iNumLoops;                        // 0x24
    int m_iBehaviourIndex;                  // 0x28
    int m_iLoopIndex;                       // 0x2C
};
typedef char AxonBehaviourManagerSequentialSize[sizeof(Axon_Behaviour_Manager_Sequential) == 48 ? 1 : -1];

// Runs one of its behaviour types.
class Axon_Behaviour_Manager_OneOf : public Axon_Behaviour {
public:
    Axon_Behaviour_Manager_OneOf(Axon_Brain *pxBrain);
    virtual ~Axon_Behaviour_Manager_OneOf();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause() {}
    virtual void Unpause() {}
    virtual void PerFrameUpdate(float fTimeslice) {}
    virtual void Update(const float fTimeslice);

public:
    Axon_Brain *m_pxBrain;                  // 0x18
protected:
    int m_iNumBehaviours;                   // 0x1C
    unsigned int *m_puBehaviourTypes;       // 0x20
    unsigned int m_uCurrentBehaviourID;     // 0x24
};
typedef char AxonBehaviourManagerOneOfSize[sizeof(Axon_Behaviour_Manager_OneOf) == 40 ? 1 : -1];

// Runs its behaviour types at random, looping a set number of times or only once.
class Axon_Behaviour_Manager_Random : public Axon_Behaviour {
public:
    Axon_Behaviour_Manager_Random(Axon_Brain *pxBrain);
    virtual ~Axon_Behaviour_Manager_Random();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause() {}
    virtual void Unpause() {}
    virtual void PerFrameUpdate(float fTimeslice) {}
    virtual void Update(const float fTimeslice);

public:
    Axon_Brain *m_pxBrain;                  // 0x18
protected:
    int m_iNumBehaviours;                   // 0x1C
    unsigned int *m_puBehaviourTypes;       // 0x20
    int m_iNumLoops;                        // 0x24
    bool m_bOnceOnlyExecution;              // 0x28
    int m_iLoopIndex;                       // 0x2C
    int m_iBehaviourIndex;                  // 0x30
};
typedef char AxonBehaviourManagerRandomSize[sizeof(Axon_Behaviour_Manager_Random) == 52 ? 1 : -1];

// Runs all its behaviour types at once.
class Axon_Behaviour_Manager_Concurrent : public Axon_Behaviour {
public:
    Axon_Behaviour_Manager_Concurrent(Axon_Brain *pxBrain);
    virtual ~Axon_Behaviour_Manager_Concurrent();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause() {}
    virtual void Unpause() {}
    virtual void PerFrameUpdate(float fTimeslice) {}
    virtual void Update(const float fTimeslice);

public:
    Axon_Brain *m_pxBrain;                  // 0x18
protected:
    int m_iNumBehaviours;                   // 0x1C
    unsigned int *m_puBehaviourTypes;       // 0x20
};
typedef char AxonBehaviourManagerConcurrentSize[sizeof(Axon_Behaviour_Manager_Concurrent) == 36 ? 1 : -1];

#endif
