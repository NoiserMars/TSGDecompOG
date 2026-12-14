#ifndef AXON_BEHAVIOUR_H
#define AXON_BEHAVIOUR_H
#include "Axon_NativeSupport.h"
class Asura_Chunk_Stream;
class Asura_Message;
//-----------------------------------------------------------------------------
// Purpose: AI behaviour base. Behaviours form a tree under a brain (siblings, children, a stack child) and are
//          activated, paused, updated and deactivated through it.
//-----------------------------------------------------------------------------
class Axon_Behaviour {
public:
    Axon_Behaviour(const unsigned int uType);
    bool DoActivate();
    void DoDeactivate();
    virtual ~Axon_Behaviour() = 0;
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
protected:
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool Activate();
    virtual void Deactivate();
    virtual void Pause();
    virtual void Unpause();
    virtual void PerFrameUpdate(float fTimeslice);
    virtual void Update(float fTimeslice);
public:
    unsigned int m_uID;                                         // 0x04
    union {
        unsigned int m_uBehaviourFlags;                         // 0x08 the low 16 bits hold the behaviour type
        struct {
            unsigned int m_bActivateCalled:1, m_bIsPaused:1, m_bDEPRECATED:1,
                m_bIsFinished:1, m_bIsInError:1, A_B_Unused:11, m_uType:16;
        };
    };
    Axon_Behaviour *m_pxSibling, *m_pxChild, *m_pxStackChild;   // 0x0C, 0x10, 0x14
    bool UnlinkChild(Axon_Behaviour *pxChildBehaviour);
    Axon_Behaviour *GetSiblingWithType(const unsigned int uBehaviourType) const;
    bool UnlinkSibling(Axon_Behaviour *pxSiblingBehaviour);
    Axon_Behaviour *UnlinkSiblingWithType(const unsigned int uBehaviourType);
    bool DoHandleMessage(const Asura_Message *pxMessage, const bool bAlwaysHandle);
    void DoPause();
    void DoUnpause();
    void DoPerFrameUpdate(const float fTimeslice);
    void DoUpdate(const float fTimeslice);
    void LinkSibling(Axon_Behaviour *pxSiblingBehaviour);
    void LinkChild(Axon_Behaviour *pxChild);
    Axon_Behaviour *GetChildWithType(Axon_Behaviour *pxStartBehaviour, const unsigned int uBehaviourType,
                                     const bool bFullTreeSearch) const;
    Axon_Behaviour *UnlinkChildWithType(Axon_Behaviour *pxStartBehaviour, const unsigned int uBehaviourType,
                                        const bool bFullTreeSearch);
    unsigned int GetType() const { return m_uBehaviourFlags & 0xffff; }
    bool IsPaused() const { return m_bIsPaused; }
    bool HasActivateBeenCalled() const { return m_bActivateCalled; }
    Axon_Behaviour *GetSibling() const { return m_pxSibling; }
    Axon_Behaviour *GetChild() const { return m_pxChild; }
};
typedef char AxonBehaviourRecoveredSize[sizeof(Axon_Behaviour)==24?1:-1];
#endif
