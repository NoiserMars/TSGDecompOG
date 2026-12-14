// Base AI behaviour. Behaviours form a tree under a brain. Each one forwards activation, deactivation, pausing,
// messages and updates to its children before (or after) its own work. The tree is searched and unlinked by
// behaviour type. Virtual defaults do nothing.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// The file's memory-management static.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Axon_Behaviour.h"
#include "Axon_Brain.h"
#include "Asura_Chunk_Stream.h"

Axon_Behaviour::Axon_Behaviour(const unsigned int uType)
{
    m_uID = Axon_Brain::GetNextBehaviourID();
    m_bActivateCalled = false;
    m_bIsPaused = false;
    m_bDEPRECATED = true;
    m_bIsFinished = false;
    m_bIsInError = false;
    m_uType = uType;
    m_pxSibling = 0;
    m_pxChild = 0;
    m_pxStackChild = 0;
}

Axon_Behaviour::~Axon_Behaviour()
{
}

void Axon_Behaviour::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uType = m_uType;
    int iVersion;                                
    xStream >> iVersion;
    if (iVersion == 1) {
        xStream >> m_uBehaviourFlags;
    }
    m_uType = uType;
}

void Axon_Behaviour::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1;
    xStream << m_uBehaviourFlags;
}

bool Axon_Behaviour::DoHandleMessage(const Asura_Message *pxMessage, const bool bAlwaysHandle)
{
    if (!HasActivateBeenCalled() && !bAlwaysHandle) {
        return false;
    }

    bool bReturnValue = HandleMessage(pxMessage);
    Axon_Behaviour *pxChild = m_pxChild;         
    while (pxChild) {
        bReturnValue |= pxChild->DoHandleMessage(pxMessage, bAlwaysHandle);
        pxChild = pxChild->m_pxSibling;
    }
    return bReturnValue;
}

inline bool Axon_Behaviour::HandleMessage(const Asura_Message *)
{
    return false;
}

bool Axon_Behaviour::DoActivate()
{
    if (HasActivateBeenCalled()) {
        return true;
    }

    if (m_bIsPaused) {
        DoUnpause();
        return true;
    }

    m_bActivateCalled = true;
    if (!Activate()) {
        return false;
    }

    m_bIsPaused = false;
    m_bIsFinished = false;
    m_bIsInError = false;

    bool bReturnValue = true;                    
    Axon_Behaviour *pxChild = m_pxChild;         
    while (pxChild) {
        bReturnValue &= pxChild->DoActivate();
        pxChild = pxChild->m_pxSibling;
    }
    return bReturnValue;
}

inline bool Axon_Behaviour::Activate()
{
    return true;
}

void Axon_Behaviour::DoDeactivate()
{
    if (HasActivateBeenCalled() || m_bIsPaused) {
        if (HasActivateBeenCalled()) {
            Axon_Behaviour *pxChild = m_pxChild; 
            while (pxChild) {
                pxChild->DoDeactivate();
                pxChild = pxChild->m_pxSibling;
            }
            Deactivate();
            m_bActivateCalled = false;
            m_bIsPaused = false;
        } else if (m_bIsPaused) {
            DoUnpause();
            Axon_Behaviour *pxChild = m_pxChild; 
            while (pxChild) {
                pxChild->DoDeactivate();
                pxChild = pxChild->m_pxSibling;
            }
            Deactivate();
            m_bActivateCalled = false;
            m_bIsPaused = false;
        }
    }
}

inline void Axon_Behaviour::Deactivate()
{
}

void Axon_Behaviour::DoPause()
{
    if (!HasActivateBeenCalled() || m_bIsPaused) {
        return;
    }

    Axon_Behaviour *pxChild = m_pxChild;         
    while (pxChild) {
        pxChild->DoPause();
        pxChild = pxChild->m_pxSibling;
    }
    Pause();
    m_bIsPaused = true;
}

inline void Axon_Behaviour::Pause()
{
}

void Axon_Behaviour::DoUnpause()
{
    if (m_bIsPaused) {
        Unpause();
        m_bIsPaused = false;
        Axon_Behaviour *pxChild = m_pxChild;     
        while (pxChild) {
            pxChild->DoUnpause();
            pxChild = pxChild->m_pxSibling;
        }
    }
}

inline void Axon_Behaviour::Unpause()
{
}

void Axon_Behaviour::DoPerFrameUpdate(const float fTimeslice)
{
    if (!HasActivateBeenCalled() || m_bIsPaused) {
        return;
    }

    Axon_Behaviour *pxChild = m_pxChild;         
    while (pxChild) {
        pxChild->DoPerFrameUpdate(fTimeslice);
        pxChild = pxChild->m_pxSibling;
    }
    PerFrameUpdate(fTimeslice);
}

inline void Axon_Behaviour::PerFrameUpdate(float)
{
}

void Axon_Behaviour::DoUpdate(const float fTimeslice)
{
    if (!HasActivateBeenCalled() || m_bIsPaused) {
        return;
    }

    Axon_Behaviour *pxChild = m_pxChild;         
    while (pxChild) {
        pxChild->DoUpdate(fTimeslice);
        pxChild = pxChild->m_pxSibling;
    }
    Update(fTimeslice);
}

inline void Axon_Behaviour::Update(float)
{
}

void Axon_Behaviour::LinkSibling(Axon_Behaviour *pxSiblingBehaviour)
{
    if (m_pxSibling) {
        m_pxSibling->LinkSibling(pxSiblingBehaviour);
    } else {
        m_pxSibling = pxSiblingBehaviour;
    }
}

void Axon_Behaviour::LinkChild(Axon_Behaviour *pxChild)
{
    if (m_pxChild) {
        m_pxChild->LinkSibling(pxChild);
    } else {
        m_pxChild = pxChild;
    }
}

Axon_Behaviour *Axon_Behaviour::GetSiblingWithType(const unsigned int uBehaviourType) const
{
    if (m_pxSibling) {
        if (uBehaviourType == m_pxSibling->GetType()) {
            return m_pxSibling;
        }
        return m_pxSibling->GetSiblingWithType(uBehaviourType);
    }
    return 0;
}

Axon_Behaviour *Axon_Behaviour::GetChildWithType(Axon_Behaviour *pxStartBehaviour, const unsigned int uBehaviourType,
                                                 const bool bFullTreeSearch) const
{
    if (pxStartBehaviour->m_pxChild) {
        if (uBehaviourType == pxStartBehaviour->m_pxChild->GetType()) {
            return pxStartBehaviour->m_pxChild;
        }
        Axon_Behaviour *pxSibling = pxStartBehaviour->m_pxChild->GetSiblingWithType(uBehaviourType);
        if (pxSibling) {
            return pxSibling;
        }
        if (bFullTreeSearch) {
            Axon_Behaviour *pxChildBehaviour = pxStartBehaviour->m_pxChild;
            while (pxChildBehaviour) {
                Axon_Behaviour *pxFound =
                    pxChildBehaviour->GetChildWithType(pxChildBehaviour, uBehaviourType, true);
                if (pxFound) {
                    return pxFound;
                }
                pxChildBehaviour = pxChildBehaviour->m_pxSibling;
            }
        }
    }
    return 0;
}

bool Axon_Behaviour::UnlinkSibling(Axon_Behaviour *pxSiblingBehaviour)
{
    if (m_pxSibling) {
        if (m_pxSibling == pxSiblingBehaviour) {
            m_pxSibling = m_pxSibling->m_pxSibling;
            pxSiblingBehaviour->m_pxSibling = 0;
            return true;
        }
        return m_pxSibling->UnlinkSibling(pxSiblingBehaviour);
    }
    return false;
}

bool Axon_Behaviour::UnlinkChild(Axon_Behaviour *pxChildBehaviour)
{
    if (m_pxChild) {
        if (m_pxChild == pxChildBehaviour) {
            m_pxChild = m_pxChild->m_pxSibling;
            pxChildBehaviour->m_pxSibling = 0;
            return true;
        }
        if (m_pxChild->UnlinkSibling(pxChildBehaviour)) {
            return true;
        }
        Axon_Behaviour *pxBehaviour = m_pxChild; 
        while (pxBehaviour) {
            if (pxBehaviour->UnlinkChild(pxChildBehaviour)) {
                return true;
            }
            pxBehaviour = pxBehaviour->m_pxSibling;
        }
    }
    return false;
}

Axon_Behaviour *Axon_Behaviour::UnlinkSiblingWithType(const unsigned int uBehaviourType)
{
    if (m_pxSibling) {
        if (uBehaviourType == m_pxSibling->GetType()) {
            Axon_Behaviour *pxSibling = m_pxSibling;
            m_pxSibling = pxSibling->m_pxSibling;
            pxSibling->m_pxSibling = 0;
            return pxSibling;
        }
        return m_pxSibling->UnlinkSiblingWithType(uBehaviourType);
    }
    return 0;
}

Axon_Behaviour *Axon_Behaviour::UnlinkChildWithType(Axon_Behaviour *pxStartBehaviour, const unsigned int uBehaviourType,
                                                    const bool bFullTreeSearch)
{
    if (pxStartBehaviour->m_pxChild) {
        if (uBehaviourType == pxStartBehaviour->m_pxChild->GetType()) {
            Axon_Behaviour *pxChild = pxStartBehaviour->m_pxChild;
            pxStartBehaviour->m_pxChild = pxChild->m_pxSibling;
            pxChild->m_pxSibling = 0;
            return pxChild;
        }
        Axon_Behaviour *pxUnlinkedBehaviour = pxStartBehaviour->m_pxChild->UnlinkSiblingWithType(uBehaviourType);
        if (pxUnlinkedBehaviour) {
            return pxUnlinkedBehaviour;
        }
        if (bFullTreeSearch) {
            Axon_Behaviour *pxChildBehaviour = pxStartBehaviour->m_pxChild;
            while (pxChildBehaviour) {
                pxUnlinkedBehaviour =
                    pxChildBehaviour->UnlinkChildWithType(pxChildBehaviour, uBehaviourType, true);
                if (pxUnlinkedBehaviour) {
                    return pxUnlinkedBehaviour;
                }
                pxChildBehaviour = pxChildBehaviour->m_pxSibling;
            }
        }
    }
    return 0;
}
