#ifndef AXON_BRAIN_H
#define AXON_BRAIN_H
#include "Asura_List.h"
#include "Axon_Behaviour.h"
class Asura_Blueprint;

// AI pause message data: pause or unpause the brain.
class Axon_Msg_Set_Paused {
public:
    unsigned int m_uVersion;   // 0x00
    bool m_bPause;             // 0x04
};
typedef char AxonMsgSetPausedSize[sizeof(Axon_Msg_Set_Paused) == 8 ? 1 : -1];
//-----------------------------------------------------------------------------
// Purpose: AI brain. Owns a behaviour stack, queues incoming messages, updates its behaviours through the AI
//          scheduler. The game supplies the derived brain that creates the behaviours.
//-----------------------------------------------------------------------------
class Axon_Brain {
public:
    Axon_Brain(unsigned int uOwnerGuid);
    virtual ~Axon_Brain();
    virtual void Initialise();
    virtual void PostLoadInitialise() {}
    virtual void Shutdown();
    virtual void DoPerFrameUpdate(float fTimeslice);
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint) {}
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual float EvaluateBehaviour(unsigned int uBehaviourType);
    virtual Axon_Behaviour *CreateBehaviour(unsigned int, const Asura_Message *) = 0;
    virtual void DestroyBehaviour(Axon_Behaviour *&) = 0;
protected:
    virtual void RegisterCallbacks();
    virtual void UnregisterCallbacks();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void UpdateBehaviours(float fTimeslice);
public:
    void DoHandleMessage(const Asura_Message *pxMessage);
protected:
    void DoBehaviourUpdate(const float fTimeslice) { UpdateBehaviours(fTimeslice); }
    void DestroyAllBehaviours();
public:
    void PushBehaviour(Axon_Behaviour *pxBehaviour);
private:
    void AddToBottomOfStack(Axon_Behaviour *pxBehaviour);
public:
    Axon_Behaviour *PopBehaviour();
protected:
    static unsigned int GetLargestCoreBehaviourSize();
private:
    static unsigned int s_uCurrentBehaviourID;
public:
    // Next behaviour ID (IDs start at 1).
    static unsigned int GetNextBehaviourID() { return ++s_uCurrentBehaviourID; }
public:
    // NOTE: handle read through an inline call so it's read again after the test, as the original does.
    int GetBehaviourUpdateHandle() const { return m_iBehaviourUpdateHandle; }
    Axon_Behaviour *GetFirstBehaviour() const { return m_pxFirstBehaviour; }
    unsigned int m_uOwnerGuid;                 // 0x04
    int m_iBehaviourUpdateHandle;              // 0x08
    Axon_Behaviour *m_pxFirstBehaviour;        // 0x0C
    union {
        unsigned int m_uBrainFlags;            // 0x10
        struct {
            unsigned int m_bUpdatingBehaviours:1, m_bPaused:1,
                m_bActive:1, m_bCallbacksRegistered:1;
        };
    };
    Asura_List<Asura_Message> m_xMessageQueue; // 0x14
    // True if the first behaviour is the gamescene behaviour.
    bool IsOnGamescene() const;
    unsigned int GetOwnerGuid() const { return m_uOwnerGuid; }
    bool IsPaused() const { return m_bPaused; }
    bool IsActive() const { return m_bActive; }
};
typedef char AxonBrainRecoveredSize[sizeof(Axon_Brain)==40?1:-1];
#endif
