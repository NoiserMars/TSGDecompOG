// Entity system. Updates and renders every entity, delivers messages, creates client entities on demand, hands out
// GUIDs, destroys entities at the end of the update.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Entity.h"
#include "Asura_Entity_Server.h"
#include "Asura_Entity_Renderable.h"
#include "Asura_Entity_Player.h"
#include "Asura_Entity_System.h"
#include "Asura_Entity_PeriodicClientUpdateList.h"
#include "Asura_CombinedList.h"
#include "Asura_Classified_List.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_LOS.h"
#include "Asura_SortedRender.h"
#include "Asura_Attractor_EntityViews.h"
#include "Asura_ClientEntity_CutsceneController.h"
#include "Asura_ClientEntity_Glass.h"
#include "Asura_ClientEntity_LookAtTrigger.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_Entity_Server>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_Entity_Server> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_Entity_Server>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Entities destroyed during the update. If more are destroyed than fit, every list is searched instead.
#define ASURA_ENTITY_DESTROY_LIST_SIZE 16
static Asura_Entity *g_apxDestroyList[ASURA_ENTITY_DESTROY_LIST_SIZE];
static unsigned int g_uDestroyListLen = 0;
static bool g_bExceededMaxListLen = false;
static bool g_bFlushingDestroyList = false;
static bool g_bCurrentlyDestroyingAllEntities = false;

bool (*Asura_Entity_System::s_pfnProjectDeliverMessageToServerEntity)(const Asura_Message *pxMessage) = 0;
bool Asura_Entity_System::s_bAssignGuidsFromCutsceneRange;
unsigned int Asura_Entity_System::NextGameCreatedGuid;
unsigned int Asura_Entity_System::NextClientGuid;
Asura_Entity_PeriodicClientUpdateList Asura_Entity_System::s_xPeriodicClientUpdateList;
Asura_Hashed_List<Asura_Entity_Server> Asura_Entity_System::s_xConstantClientUpdateList(2);

void Asura_Entity_System::Initialise()
{
    NextGameCreatedGuid = 200000;
    NextClientGuid = 999;
    s_bAssignGuidsFromCutsceneRange = false;
}

// Deletes every client and server entity.
inline void Asura_Entity_System::DestroyAllEntities()
{
    g_bCurrentlyDestroyingAllEntities = true;
    FlushDestroyList();
    Asura_Entity_Client::DestroyAllEntities();
    Asura_Entity_Server::DestroyAllEntities();
    Asura_Network::ResetPlayerStatus();
    g_bCurrentlyDestroyingAllEntities = false;
}

void Asura_Entity_System::Reset()
{
    DestroyAllEntities();

    NextGameCreatedGuid = 200000;
    NextClientGuid = 999;

    s_xPeriodicClientUpdateList.Reset();

    Asura_Hashed_List_UncountedIt<Asura_Entity_Server> xIt(&s_xConstantClientUpdateList);
    while (!xIt.Done()) {
        xIt.DeleteCurrent();
    }
}

void Asura_Entity_System::Shutdown()
{
    DestroyAllEntities();

    s_xPeriodicClientUpdateList.Reset();
}

// Tells every server entity that the level has loaded.
void Asura_Entity_System::PostLoadInitialise()
{
    Asura_Classified_List_It<Asura_Entity_Server> xIt(Asura_Entity_Server::GetList());
    while (!xIt.Done()) {
        xIt.GetCurrent()->PostLoadInitialise();
        xIt.Next();
    }
}

// Client entity created without a GUID takes the one set for it.
void Asura_Entity_System::RegisterClientEntity(Asura_Entity *pxEntity)
{
    if (pxEntity->Guid == 999) {
        pxEntity->Guid = NextClientGuid;
        NextClientGuid = 999;
    }
}

unsigned int Asura_Entity_System::GetCreatedByGameGuid()
{
    return NextGameCreatedGuid++;
}

void Asura_Entity_System::RegisterServerEntity(Asura_Entity *pxEntity, bool bCreatedByGame)
{
    pxEntity->Guid = GetCreatedByGameGuid();
}

// Keeps the next game-created GUID above one already in use.
void Asura_Entity_System::RegisterGameCreatedGuid(unsigned int uGuid)
{
    if (uGuid >= NextGameCreatedGuid)
        NextGameCreatedGuid = uGuid + 1;
}

// Passes a message to the client entity it's from, creating the entity if there's none yet.
bool Asura_Entity_System::DeliverMessageToClientEntity(const Asura_Message *pxMessage)
{
    if (!Asura_Network::Project_ShouldMessageBeHandledOnClient(pxMessage))
        return true;

    if (Asura_Entity_Client::HasRecentlyBeenDestroyed(pxMessage->From))
    {
        return false;
    }

    Asura_Entity *pxEntity = Asura_Entity_Client::FindObject(pxMessage->From, true);

    bool bDealtWithMessage = false;
    if (pxEntity)
    {
        if (!pxEntity->IsDestroyed())
        {
            pxEntity->HandleMessage(pxMessage);
        }
        bDealtWithMessage = true;
    }
    else
    {
        if (!g_bCurrentlyDestroyingAllEntities)
        {
            NextClientGuid = pxMessage->From;

            if (ClientCreateEntity(pxMessage))
            {
                bDealtWithMessage = true;
            }

            NextClientGuid = 999;
        }
    }
    return bDealtWithMessage;
}

// Passes a message to the server entity it's for; the project hook may take it first.
bool Asura_Entity_System::DeliverMessageToServerEntity(const Asura_Message *pxMessage)
{
    if (!Asura_Network::s_pfnProject_ServerMessageHandler)
    {
        return false;
    }

    if (s_pfnProjectDeliverMessageToServerEntity)
    {
        if (s_pfnProjectDeliverMessageToServerEntity(pxMessage))
        {
            return true;
        }
    }

    Asura_Entity_Server *pxEntity = Asura_Entity_Server::FindEntity(pxMessage->To);
    if (pxEntity)
    {
        pxEntity->HandleMessage(pxMessage);
        return true;
    }

    return false;
}

bool Asura_Entity_System::DeliverMessageToPlayerEntity(const Asura_Message *pxMessage)
{
    Asura_Entity_Player *pxPlayer = Asura_Entity_Player::s_xList.FindObject(pxMessage->To, false);
    if (pxPlayer)
    {
        pxPlayer->HandleMessage(pxMessage);
        return true;
    }

    return false;
}

// Hands a message to every player but the one it is from.
bool Asura_Entity_System::DeliverMessageToOtherPlayers(const Asura_Message *pxMessage)
{
    Asura_Hashed_List_It<Asura_Entity_Player> xIterator(&Asura_Entity_Player::s_xList);
    while (!xIterator.Done())
    {
        Asura_Entity_Player *pxPlayer = xIterator.GetCurrent();
        xIterator.Next();

        if (pxMessage->From != pxPlayer->GetGuid())
        {
            pxPlayer->HandleMessage(pxMessage);
        }
    }

    return true;
}

bool Asura_Entity_System::DeliverMessageToAllPlayers(const Asura_Message *pxMessage)
{
    Asura_Hashed_List_It<Asura_Entity_Player> xIterator(&Asura_Entity_Player::s_xList);
    while (!xIterator.Done())
    {
        Asura_Entity_Player *pxPlayer = xIterator.GetCurrent();
        xIterator.Next();

        if (pxPlayer)
        {
            pxPlayer->HandleMessage(pxMessage);
        }
    }

    return true;
}

// Updates server entities (on the server), then client entities of the given lists.
void Asura_Entity_System::Update(Asura_Classified_List<Asura_Entity_Client> &xClientList,
                                 Asura_Classified_List<Asura_Entity_Server> &xServerList)
{
    if (Asura_Network::s_pfnProject_ServerMessageHandler)
    {
        Asura_Classified_List_It<Asura_Entity_Server> xIt(&xServerList);
        while (!xIt.Done())
        {
            Asura_Entity_Server *pxEntity = xIt.GetCurrent();
            xIt.Next();

            if (pxEntity &&
                !pxEntity->IsDestroyed())
            {
                pxEntity->Update();
            }
        }
    }

    Asura_Classified_List_It<Asura_Entity_Client> xIt(&xClientList);
    while (!xIt.Done())
    {
        Asura_Entity_Client *pxEntity = xIt.GetCurrent();
        xIt.Next();

        if (pxEntity &&
            !pxEntity->IsDestroyed())
        {
            pxEntity->Update();
        }
    }
}

void Asura_Entity_System::Update()
{
    Asura_StaticMessage_System::Update();
    Update(Asura_Entity_Client::s_xUpdateableList, Asura_Entity_Server::s_xUpdateableList);
    FlushDestroyList();
}

// Sends periodic client updates (all of them if asked), then those of every-frame entities.
void Asura_Entity_System::GetClientUpdates(bool bSendingThisFrame)
{
    if (bSendingThisFrame)
    {
        s_xPeriodicClientUpdateList.FinishClientUpdates();
    }
    else
    {
        s_xPeriodicClientUpdateList.DoSomeClientUpdates();
    }

    Asura_Hashed_List_It<Asura_Entity_Server> xIt(&s_xConstantClientUpdateList);
    while (!xIt.Done())
    {
        if (!xIt.GetCurrent()->IsDestroyed())
        {
            xIt.GetCurrent()->MakeClientUpdateMessage();
        }
        xIt.Next();
    }
}

void Asura_Entity_System::BeginRender()
{
    Asura_SortedRender::Start();
}

// Renders every live entity of the list.
void Asura_Entity_System::Render(Asura_Classified_List<Asura_Entity_Renderable> &xList)
{
    Asura_Classified_List_It<Asura_Entity_Renderable> xIt(&xList);
    while (!xIt.Done())
    {
        Asura_Entity_Renderable *pxEntity = xIt.GetCurrent();
        xIt.Next();

        if (!pxEntity->IsDestroyed())
        {
            pxEntity->Render();
        }
    }
}

// LOS test against every entity except the one to ignore: renderable entities on a client, the server's physical
// objects otherwise.
void Asura_Entity_System::FindEntityInLOS(const Asura_LOS_InputData *pxInputData, Asura_LOS_OutputData *pxOutputData)
{
    if (!pxInputData || !pxOutputData)
    {
        return;
    }

    unsigned int uIgnore = pxInputData->m_uEntityToIgnore;

    if (Asura_Network::s_pfnProject_ClientMessageHandler)
    {
        Asura_Classified_List_It<Asura_Entity_Renderable> xIterator(Asura_Entity_Renderable::GetList());

        while (!xIterator.Done())
        {
            Asura_Entity_Renderable *pxEntity = xIterator.GetCurrent();
            xIterator.Next();

            if (!pxEntity->IsDestroyed())
            {
                if (uIgnore == 999 || uIgnore != pxEntity->GetGuid())
                {
                    pxEntity->LOSTest(pxInputData, pxOutputData);
                }
            }
        }
    }
    else
    {
        Asura_Hashed_List_It<Asura_ServerEntity_PhysicalObject> xIterator(&Asura_ServerEntity_PhysicalObject::s_xList);
        while (!xIterator.Done())
        {
            Asura_ServerEntity_PhysicalObject *pxEntity = xIterator.GetCurrent();
            if (!pxEntity->IsDestroyed())
            {
                if (uIgnore == 999 || uIgnore != pxEntity->GetGuid())
                {
                    pxEntity->LOSTest(pxInputData, pxOutputData);
                }
            }
            xIterator.Next();
        }
    }
}

// Creates the client entity a message is for. Project entities first; the engine creates the cutscene controller,
// glass and look-at triggers; messages that need no entity count as handled.
bool Asura_Entity_System::ClientCreateEntity(const Asura_Message *pxMessage)
{
    if (!Project_ClientCreateEntity(pxMessage))
    {
        switch (pxMessage->m_usMsgID)
        {
        case ASURA_MSG_DESTRUCT:
        case ASURA_MSG_HIDE:
        case ASURA_MSG_UNHIDE:
        case ASURA_MSG_CUTSCENECONTROLLER_UPDATEEVENTSTATE:
        case 108:
            break;

        case ASURA_MSG_ACTIVATE:
        case ASURA_MSG_DEACTIVATE:
        case ASURA_MSG_PFX_START:
            if (pxMessage->m_usEntityClassification == AsuraEntityClass_PFX_Effect || pxMessage->m_usEntityClassification == AsuraEntityClass_ParticleGenerator)
            {
                break;
            }
        case ASURA_MSG_CUTSCENECONTROLLER_CLIENTUPDATE:
        default:
            return false;

        case ASURA_MSG_CUTSCENECONTROLLER_PROFILE_CUTSCENE:
        case ASURA_MSG_CUTSCENECONTROLLER_ACTIVATE:
            {
                Asura_ClientEntity_CutsceneController *pxController = new Asura_ClientEntity_CutsceneController();
                if (pxController)
                {
                    pxController->HandleMessage(pxMessage);
                }
            }
            break;

        case 106:
            Asura_ClientEntity_Glass::Create(pxMessage);
            break;

        case ASURA_MSG_CLIENTUPDATE:
            switch (pxMessage->m_usEntityClassification)
            {
            default:
                return false;

            case AsuraEntityClass_LookAtTrigger:
                {
                    Asura_ClientEntity_LookAtTrigger *pxEntity = Asura_ClientEntity_LookAtTrigger::Create(pxMessage->From);
                    if (pxEntity)
                    {
                        pxEntity->HandleMessage(pxMessage);
                    }
                }
                break;
            }
            break;
        }
    }

    return true;
}

// Queues a destroyed entity. Once the list is full, every entity list is searched at the next flush.
void Asura_Entity_System::AddToDestroyList(Asura_Entity *pxEntity)
{
    if (g_uDestroyListLen >= ASURA_ENTITY_DESTROY_LIST_SIZE)
    {
        g_bExceededMaxListLen = true;
        return;
    }

    g_apxDestroyList[g_uDestroyListLen++] = pxEntity;
}

// Removes a deleted entity from the destroy list (last entry fills its place).
void Asura_Entity_System::RemoveFromDestroyList(Asura_Entity *pxEntity)
{
    if (!g_bFlushingDestroyList && !g_bExceededMaxListLen)
    {
        for (unsigned int u = 0; u < g_uDestroyListLen; u++)
        {
            if (pxEntity == g_apxDestroyList[u])
            {
                g_apxDestroyList[u] = g_apxDestroyList[--g_uDestroyListLen];
                return;
            }
        }
    }
}

// Deletes destroyed entities: those in the destroy list, or every destroyed entity of both lists if it overflowed.
void Asura_Entity_System::FlushDestroyList()
{
    g_bFlushingDestroyList = true;

    if (g_bExceededMaxListLen)
    {
        g_bExceededMaxListLen = false;

        for (unsigned int u = 0; u < 2; u++)
        {
            if (u)
            {
                Asura_Classified_List_It<Asura_Entity_Client> xIt(Asura_Entity_Client::GetList());
                while (!xIt.Done())
                {
                    Asura_Entity_Client *pxEntity = xIt.GetCurrent();
                    xIt.Next();
                    if (pxEntity->IsDestroyed()) delete pxEntity;
                }
            }
            else
            {
                Asura_Classified_List_It<Asura_Entity_Server> xIt(Asura_Entity_Server::GetList());
                while (!xIt.Done())
                {
                    Asura_Entity_Server *pxEntity = xIt.GetCurrent();
                    xIt.Next();
                    if (pxEntity->IsDestroyed()) delete pxEntity;
                }
            }
        }
    }
    else
    {
        while (g_uDestroyListLen)
        {
            delete g_apxDestroyList[--g_uDestroyListLen];
        }
    }

    g_uDestroyListLen = 0;
    g_bFlushingDestroyList = false;
}
