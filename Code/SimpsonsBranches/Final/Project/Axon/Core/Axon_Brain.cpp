// AI brain. Owns a behaviour stack (m_pxFirstBehaviour, linked through m_pxStackChild); the top one updates each
// frame. Messages that arrive during the behaviour update are queued and handled afterwards. A created behaviour is
// activated by the message handler that pushes it, destroyed if activation fails. Pop unpauses the new top before
// deactivating the old one.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Brain.h"
#include "Axon_Behaviour_Manager.h"   // Axon_Msg_Create_Manager_Behaviour
#include "Axon_System.h"
#include "Asura_Callback.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Chunk_Stream.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

unsigned int Axon_Brain::s_uCurrentBehaviourID;

inline void Axon_Brain::AddToBottomOfStack(Axon_Behaviour *pxBehaviour)
{
    if (!m_pxFirstBehaviour) {
        m_pxFirstBehaviour = pxBehaviour;
    } else {
        Axon_Behaviour *pxLast = m_pxFirstBehaviour;
        while (pxLast->m_pxStackChild) {
            pxLast = pxLast->m_pxStackChild;
        }
        pxLast->m_pxStackChild = pxBehaviour;
    }
}

inline Axon_Behaviour *Axon_Brain::PopBehaviour()
{
    if (m_pxFirstBehaviour) {
        Axon_Behaviour *pxBehaviour = m_pxFirstBehaviour;
        m_pxFirstBehaviour = pxBehaviour->m_pxStackChild;
        if (m_pxFirstBehaviour) {
            m_pxFirstBehaviour->DoUnpause();
        }
        return pxBehaviour;
    }
    return 0;
}

Axon_Brain::Axon_Brain(unsigned int uOwnerGuid)
    : m_uOwnerGuid(uOwnerGuid), m_iBehaviourUpdateHandle(-1), m_pxFirstBehaviour(0), m_uBrainFlags(0)
{
    Axon_System::s_xBrainList.PushHead(this);
}

Axon_Brain::~Axon_Brain()
{
    Axon_System::s_xBrainList.RemoveFromList(this);
}

void Axon_Brain::Initialise()
{
    RegisterCallbacks();
    m_bActive = true;
}

void Axon_Brain::Shutdown()
{
    m_bActive = false;
    UnregisterCallbacks();
    DestroyAllBehaviours();
}

void Axon_Brain::DoHandleMessage(const Asura_Message *pxMessage)
{
    if (m_bUpdatingBehaviours) {
        Asura_Message *pxNewMessage = Asura_Network::DuplicateMessage(pxMessage, false);
        m_xMessageQueue.PushHead(pxNewMessage);
    } else {
        HandleMessage(pxMessage);
    }
}

void Axon_Brain::DoPerFrameUpdate(const float fTimeslice)
{
    if (m_bPaused || !m_bActive) {
        return;
    }

    if (m_pxFirstBehaviour) {
        m_bUpdatingBehaviours = true;
        m_pxFirstBehaviour->DoPerFrameUpdate(fTimeslice);
        m_bUpdatingBehaviours = false;
    }

    if (m_xMessageQueue.m_iNumEntries) {
        Asura_Message *pxMessage;
        while ((pxMessage = m_xMessageQueue.PopTailObject()) != 0) {
            HandleMessage(pxMessage);
            Asura_Network::DestroyMessage(pxMessage);
        }
    }
}

void Axon_Brain::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;

    if (iVersion == 4) {
        xStream >> m_uBrainFlags;
        int iNumTopBehaviours;
        xStream >> iNumTopBehaviours;
        for (int iStackIndex = 0; iStackIndex < iNumTopBehaviours; ++iStackIndex) {
            unsigned int uBehaviourType;
            xStream >> uBehaviourType;
            Axon_Behaviour *pxTopBehaviour = CreateBehaviour(uBehaviourType, 0);
            if (pxTopBehaviour) {
                AddToBottomOfStack(pxTopBehaviour);
                pxTopBehaviour->ReadFromChunkStream(xStream);
            }
        }
    } else if (iVersion == 3) {
        unsigned int uPaused;
        xStream >> uPaused;
        m_bPaused = (uPaused != 0);
        int iNumTopBehaviours;
        xStream >> iNumTopBehaviours;
        for (int iStackIndex = 0; iStackIndex < iNumTopBehaviours; ++iStackIndex) {
            unsigned int uBehaviourType;
            xStream >> uBehaviourType;
            Axon_Behaviour *pxTopBehaviour = CreateBehaviour(uBehaviourType, 0);
            if (pxTopBehaviour) {
                AddToBottomOfStack(pxTopBehaviour);
                pxTopBehaviour->ReadFromChunkStream(xStream);
            }
        }
    } else if (iVersion == 2) {
        int iNumTopBehaviours;
        xStream >> iNumTopBehaviours;
        for (int iStackIndex = 0; iStackIndex < iNumTopBehaviours; ++iStackIndex) {
            int iBehaviourType;
            xStream >> iBehaviourType;
            Axon_Behaviour *pxTopBehaviour = CreateBehaviour(iBehaviourType, 0);
            if (pxTopBehaviour) {
                AddToBottomOfStack(pxTopBehaviour);
                pxTopBehaviour->ReadFromChunkStream(xStream);
            }
        }
    } else if (iVersion == 1) {
        int iNumTopBehaviours;
        xStream >> iNumTopBehaviours;
        for (int iStackIndex = 0; iStackIndex < iNumTopBehaviours; ++iStackIndex) {
            int iBehaviourType;
            xStream >> iBehaviourType;
            Axon_Behaviour *pxTopBehaviour = CreateBehaviour(iBehaviourType, 0);
            if (pxTopBehaviour) {
                AddToBottomOfStack(pxTopBehaviour);
                pxTopBehaviour->ReadFromChunkStream(xStream);
                int iNumSiblingBehaviours;
                xStream >> iNumSiblingBehaviours;
                for (int iSiblingIndex = 0; iSiblingIndex < iNumSiblingBehaviours; ++iSiblingIndex) {
                    xStream >> iBehaviourType;
                    Axon_Behaviour *pxSiblingBehaviour = CreateBehaviour(iBehaviourType, 0);
                    if (pxSiblingBehaviour) {
                        pxTopBehaviour->LinkSibling(pxSiblingBehaviour);
                        pxSiblingBehaviour->ReadFromChunkStream(xStream);
                    }
                }
            }
        }
    }

    if (m_bCallbacksRegistered) {
        RegisterCallbacks();
    }
}

void Axon_Brain::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 4;
    xStream << m_uBrainFlags;

    int iNumTopBehaviours = 0;
    for (Axon_Behaviour *pxTopBehaviour = m_pxFirstBehaviour; pxTopBehaviour; pxTopBehaviour = pxTopBehaviour->m_pxStackChild) {
        ++iNumTopBehaviours;
    }
    xStream << iNumTopBehaviours;

    for (Axon_Behaviour *pxTopBehaviour = m_pxFirstBehaviour; pxTopBehaviour; pxTopBehaviour = pxTopBehaviour->m_pxStackChild) {
        unsigned int uBehaviourType = pxTopBehaviour->GetType();
        xStream << uBehaviourType;
        if (uBehaviourType) {
            pxTopBehaviour->WriteToChunkStream(xStream);
        }
    }
}

float Axon_Brain::EvaluateBehaviour(unsigned int uBehaviourType)
{
    return 0.0f;
}

void Axon_Brain::RegisterCallbacks()
{
    if (m_iBehaviourUpdateHandle == -1) {
        Asura_Callback_Float<Axon_Brain> xBehaviourUpdateCallback(this, &Axon_Brain::DoBehaviourUpdate);
        m_iBehaviourUpdateHandle = Axon_System::s_xBehaviourUpdateScheduler.RegisterCallback(0.1f, &xBehaviourUpdateCallback);
    }
    m_bCallbacksRegistered = true;
}

void Axon_Brain::UnregisterCallbacks()
{
    m_bCallbacksRegistered = false;
    if (m_iBehaviourUpdateHandle != -1) {
        Axon_System::s_xBehaviourUpdateScheduler.UnregisterCallback(GetBehaviourUpdateHandle());
        m_iBehaviourUpdateHandle = -1;
    }
}

bool Axon_Brain::HandleMessage(const Asura_Message *pxMessage)
{
    bool bHandledMessage = false;
    bool bPassToBehaviours = false;

    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_ACTIVATE:
        if (!m_bActive) {
            RegisterCallbacks();
            m_bActive = true;
        }
        bHandledMessage = true;
        break;

    case ASURA_MSG_DEACTIVATE:
        if (m_bActive) {
            m_bActive = false;
            UnregisterCallbacks();
            DestroyAllBehaviours();
        }
        bHandledMessage = true;
        break;

    case ASURA_MSG_AXON_SET_PAUSED: {
        if (m_bActive) {
            const Axon_Msg_Set_Paused *pxData = (const Axon_Msg_Set_Paused *)pxMessage->m_pData;
            if (pxData) {
                if (pxData->m_bPause != m_bPaused) {
                    if (pxData->m_bPause) {
                        if (m_pxFirstBehaviour) {
                            m_pxFirstBehaviour->DoPause();
                        }
                        UnregisterCallbacks();
                    } else {
                        RegisterCallbacks();
                        if (m_pxFirstBehaviour) {
                            m_pxFirstBehaviour->DoUnpause();
                        }
                    }
                    m_bPaused = pxData->m_bPause;
                }
            }
        }
        bHandledMessage = true;
        break;
    }

    case ASURA_MSG_AXON_CREATE_GOAL: {
        const Axon_Msg_Create_Manager_Behaviour *pxData = (const Axon_Msg_Create_Manager_Behaviour *)pxMessage->m_pData;
        if (pxData) {
            switch (pxData->m_iOperationMode) {
            case 1: {
                Axon_Behaviour *pxBehaviour = CreateBehaviour(1, pxMessage);
                if (pxBehaviour) {
                    if (pxBehaviour->DoActivate()) {
                        PushBehaviour(pxBehaviour);
                    } else {
                        pxBehaviour->DoDeactivate();
                        DestroyBehaviour(pxBehaviour);
                    }
                }
                bHandledMessage = true;
                break;
            }
            case 2: {
                Axon_Behaviour *pxBehaviour = CreateBehaviour(2, pxMessage);
                if (pxBehaviour) {
                    if (pxBehaviour->DoActivate()) {
                        PushBehaviour(pxBehaviour);
                    } else {
                        pxBehaviour->DoDeactivate();
                        DestroyBehaviour(pxBehaviour);
                    }
                }
                bHandledMessage = true;
                break;
            }
            case 3: {
                Axon_Behaviour *pxBehaviour = CreateBehaviour(3, pxMessage);
                if (pxBehaviour) {
                    if (pxBehaviour->DoActivate()) {
                        PushBehaviour(pxBehaviour);
                    } else {
                        pxBehaviour->DoDeactivate();
                        DestroyBehaviour(pxBehaviour);
                    }
                }
                bHandledMessage = true;
                break;
            }
            case 4: {
                Axon_Behaviour *pxBehaviour = CreateBehaviour(4, pxMessage);
                if (pxBehaviour) {
                    if (pxBehaviour->DoActivate()) {
                        PushBehaviour(pxBehaviour);
                    } else {
                        pxBehaviour->DoDeactivate();
                        DestroyBehaviour(pxBehaviour);
                    }
                }
                bHandledMessage = true;
                break;
            }
            }
        }
        break;
    }

    case ASURA_MSG_AXON_GAMESCENE_LEAVE_GAMESCENE_AI:
    case ASURA_MSG_AXON_GAMESCENE_LEAVE_NODE_IF_THERE:
    case ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_CANCEL:
    case ASURA_MSG_AXON_GAMESCENE_FORCE_ACTOR_EXIT:
    case ASURA_MSG_AXON_GAMESCENE_LEAVE_NODE:
    case ASURA_MSG_AXON_GAMESCENE_ALWAYS_STOP_AT_NODE:
    case ASURA_MSG_AXON_GAMESCENE_ACTOR_ATTRACT_TO_NODE:
        bPassToBehaviours = true;
        break;

    case ASURA_MSG_AXON_GAMESCENE_PATHFIND_TO_NODE:
    case ASURA_MSG_AXON_GAMESCENE_TELEPORT_TO_NODE:
    case ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_PULSE:
    case ASURA_MSG_AXON_GAMESCENE_ATTRACT_TO_NODE:
        if (!m_pxFirstBehaviour ||
            (m_pxFirstBehaviour->GetType() != 5 && !m_pxFirstBehaviour->GetChildWithType(m_pxFirstBehaviour, 5, true))) {
            Axon_Behaviour *pxBehaviour = CreateBehaviour(5, 0);
            if (pxBehaviour) {
                if (pxBehaviour->DoActivate()) {
                    PushBehaviour(pxBehaviour);
                    pxBehaviour->DoHandleMessage(pxMessage, false);
                } else {
                    pxBehaviour->DoDeactivate();
                    DestroyBehaviour(pxBehaviour);
                }
                bHandledMessage = true;
            }
        } else {
            bPassToBehaviours = true;
        }
        break;

    case ASURA_MSG_AXON_GAMESCENE_ANIM_SEQUENCE:
    default:
        bPassToBehaviours = true;
        break;
    }

    if (bPassToBehaviours && m_pxFirstBehaviour) {
        bHandledMessage |= m_pxFirstBehaviour->DoHandleMessage(pxMessage, false);
    }
    return bHandledMessage;
}

void Axon_Brain::UpdateBehaviours(float fTimeslice)
{
    if (m_bPaused || !m_bActive) {
        return;
    }

    if (m_pxFirstBehaviour) {
        m_bUpdatingBehaviours = true;
        m_pxFirstBehaviour->DoUpdate(fTimeslice);
        if (m_pxFirstBehaviour->m_bIsFinished || m_pxFirstBehaviour->m_bIsInError) {
            Axon_Behaviour *pxOldBehaviour = PopBehaviour();
            pxOldBehaviour->DoDeactivate();
            DestroyBehaviour(pxOldBehaviour);
        }
        m_bUpdatingBehaviours = false;
    }

    if (m_xMessageQueue.m_iNumEntries) {
        Asura_Message *pxMessage;
        while ((pxMessage = m_xMessageQueue.PopTailObject()) != 0) {
            HandleMessage(pxMessage);
            Asura_Network::DestroyMessage(pxMessage);
        }
    }
}

void Axon_Brain::DestroyAllBehaviours()
{
    Axon_Behaviour *pxBehaviour = PopBehaviour();
    while (pxBehaviour) {
        pxBehaviour->DoDeactivate();
        DestroyBehaviour(pxBehaviour);
        pxBehaviour = PopBehaviour();
    }
}

void Axon_Brain::PushBehaviour(Axon_Behaviour *pxBehaviour)
{
    if (pxBehaviour) {
        if (m_pxFirstBehaviour) {
            m_pxFirstBehaviour->DoPause();
        }
        pxBehaviour->m_pxStackChild = m_pxFirstBehaviour;
        m_pxFirstBehaviour = pxBehaviour;
    }
}

unsigned int Axon_Brain::GetLargestCoreBehaviourSize()
{
    return 252;
}
