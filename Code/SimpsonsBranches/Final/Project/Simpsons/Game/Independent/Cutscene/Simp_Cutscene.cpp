// TSG cutscene. Initialise / Finish tell every server actor with a brain to pause / resume it.
// Cutscene flag 0x100000 also hides/shows the actor for the cutscene; 0x200000 pauses w/o hiding.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_Cutscene.h"
#include "Simp_ServerEntity_Actor.h"
#include "Asura_HashedList.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Axon_Project_Messages.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Simp_Cutscene::Simp_Cutscene(const Asura_String &xName)
    : Asura_Cutscene(xName)
{
}

Simp_Cutscene::~Simp_Cutscene()
{
}

// Tells the actors the cutscene is starting.
void Simp_Cutscene::Initialise()
{
    Asura_Cutscene::Initialise();

    if (m_iCutsceneFlags & 0x100000)
    {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_CUTSCENE, sizeof(Axon_Msg_Cutscene), 0, 0);
        if (pxMessage)
        {
            Axon_Msg_Cutscene *pxData = (Axon_Msg_Cutscene *)pxMessage->m_pData;
            if (pxData)
            {
                pxData->m_uAllFlags = 0;
                pxData->m_bCutsceneStarting = true;
                pxData->m_bInvisibleByCutscene = true;
                pxData->m_bPauseBrain = true;
            }
            for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Actor> xIt(&Simp_ServerEntity_Actor::s_xList); !xIt.Done(); xIt.Next())
            {
                const Simp_ServerEntity_Actor *pxActor = xIt.GetCurrent();
                if (pxActor && pxActor->m_pxBrain)
                {
                    pxMessage->To = pxActor->Guid;
                    pxMessage->From = pxActor->Guid;
                    Asura_Network::Send(pxMessage, false, true);
                }
            }
            Asura_Network::DestroyMessage(pxMessage);
        }
    }
    else if (m_iCutsceneFlags & 0x200000)
    {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_CUTSCENE, sizeof(Axon_Msg_Cutscene), 0, 0);
        if (pxMessage)
        {
            Axon_Msg_Cutscene *pxData = (Axon_Msg_Cutscene *)pxMessage->m_pData;
            if (pxData)
            {
                pxData->m_uAllFlags = 0;
                pxData->m_bCutsceneStarting = true;
                pxData->m_bPauseBrain = true;
            }
            for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Actor> xIt(&Simp_ServerEntity_Actor::s_xList); !xIt.Done(); xIt.Next())
            {
                const Simp_ServerEntity_Actor *pxActor = xIt.GetCurrent();
                if (pxActor && pxActor->m_pxBrain)
                {
                    pxMessage->To = pxActor->Guid;
                    pxMessage->From = pxActor->Guid;
                    Asura_Network::Send(pxMessage, false, true);
                }
            }
            Asura_Network::DestroyMessage(pxMessage);
        }
    }
}

// Tells the actors the cutscene has finished (same message, minus the starting flag).
void Simp_Cutscene::Finish()
{
    Asura_Cutscene::Finish();

    if (m_iCutsceneFlags & 0x100000)
    {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_CUTSCENE, sizeof(Axon_Msg_Cutscene), 0, 0);
        if (pxMessage)
        {
            Axon_Msg_Cutscene *pxData = (Axon_Msg_Cutscene *)pxMessage->m_pData;
            if (pxData)
            {
                pxData->m_uAllFlags = 0;
                pxData->m_bInvisibleByCutscene = true;
                pxData->m_bPauseBrain = true;
            }
            for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Actor> xIt(&Simp_ServerEntity_Actor::s_xList); !xIt.Done(); xIt.Next())
            {
                const Simp_ServerEntity_Actor *pxActor = xIt.GetCurrent();
                if (pxActor && pxActor->m_pxBrain)
                {
                    pxMessage->To = pxActor->Guid;
                    pxMessage->From = pxActor->Guid;
                    Asura_Network::Send(pxMessage, false, true);
                }
            }
            Asura_Network::DestroyMessage(pxMessage);
        }
    }
    else if (m_iCutsceneFlags & 0x200000)
    {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_CUTSCENE, sizeof(Axon_Msg_Cutscene), 0, 0);
        if (pxMessage)
        {
            Axon_Msg_Cutscene *pxData = (Axon_Msg_Cutscene *)pxMessage->m_pData;
            if (pxData)
            {
                pxData->m_uAllFlags = 0;
                pxData->m_bPauseBrain = true;
            }
            for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Actor> xIt(&Simp_ServerEntity_Actor::s_xList); !xIt.Done(); xIt.Next())
            {
                const Simp_ServerEntity_Actor *pxActor = xIt.GetCurrent();
                if (pxActor && pxActor->m_pxBrain)
                {
                    pxMessage->To = pxActor->Guid;
                    pxMessage->From = pxActor->Guid;
                    Asura_Network::Send(pxMessage, false, true);
                }
            }
            Asura_Network::DestroyMessage(pxMessage);
        }
    }
}
