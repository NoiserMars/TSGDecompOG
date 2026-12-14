// Network service: client machines and their players, the message pool, the received-message queue and the
// per-machine buffers of messages waiting to be sent. Machine 0 is the server's own machine on the server, and the
// server on a client.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_MessageHeader.h"
#include "Asura_Timers.h"
#include "Asura_Entity_System.h"
#include "Asura_CommandConsole.h"
#include "Asura_Handle.h"
#include "Asura_mempool.h"
#include "Asura_String.h"
#include "Asura_Core.h"
#include "Asura_Mem.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Players on one client machine.
class Asura_Network_ClientMachineStatus {
public:
    Asura_Network_ClientMachineStatus() { Reset(); }
    ~Asura_Network_ClientMachineStatus() {}

    void Initialise(unsigned int uMaxNumberOfPlayers)
    {
        m_uMaxNumberOfPlayers = uMaxNumberOfPlayers;
    }
    void Reset()
    {
        m_uNumberOfPlayers = 0;
        m_uMaxNumberOfPlayers = 0;
    }
    bool DoesMachineHavePlayer(unsigned int uPlayerGuid) const
    {
        for (unsigned int u = 0; u < m_uNumberOfPlayers; u++)
            if (m_auPlayerGuids[u] == uPlayerGuid)
                return true;
        return false;
    }
    void AddPlayer(unsigned int uGuid)
    {
        if (m_uNumberOfPlayers < m_uMaxNumberOfPlayers) {
            m_auPlayerGuids[m_uNumberOfPlayers++] = uGuid;
        } else {
            Asura_CommandConsole::Printf(L" ERROR: cannot add player %d to machine: too many players (%d) ", uGuid);
        }
    }
    unsigned int GetNumberOfPlayers() const { return m_uNumberOfPlayers; }
    unsigned int GetMaxNumberOfPlayers() const { return m_uMaxNumberOfPlayers; }
    unsigned int GetPlayerGuid(unsigned int uIndex) const { return m_auPlayerGuids[uIndex]; }

private:
    unsigned int m_uMaxNumberOfPlayers;                      // 0x00
    unsigned int m_uNumberOfPlayers;                         // 0x04
    unsigned int m_auPlayerGuids[4];                         // 0x08
};

// GUIDs of players who left; each is reused once it has been free for 30 seconds.
class Asura_Network_GuidRecycler_Entry {
public:
    unsigned int m_uGuid;
    unsigned int m_uTime;
};

class Asura_Network_GuidRecycler {
public:
    Asura_Network_GuidRecycler() { m_uNumEntries = 0; }
    void Add(unsigned int uGuid);
    unsigned int Get()
    {
        if (m_uNumEntries && Asura_Timers::s_uMilliSecondsSinceStart - m_axEntries[0].m_uTime >= 30000) {
            unsigned int uGuid = m_axEntries[0].m_uGuid;
            m_uNumEntries--;
            for (unsigned int u = 0; u < m_uNumEntries; u++)
                m_axEntries[u] = m_axEntries[u + 1];
            return uGuid;
        }
        return 999;
    }

private:
    Asura_Network_GuidRecycler_Entry m_axEntries[32];        // 0x000
    unsigned int m_uNumEntries;                              // 0x100
};

// Messages waiting to be sent to one machine, packed into one buffer. Guaranteed and unguaranteed messages each have
// their own.
class Asura_Network_MessageBuffer {
public:
    enum DestinationType { Dest_Server = 0, Dest_Client1 = 1 };

    Asura_Network_MessageBuffer(int iDestination, bool bGuaranteed)
    {
        m_pcBuffer = new char[1266];
        m_uPosition = 0;
        m_uMsgCount = 0;
        m_iDestination = iDestination;
        m_bGuaranteed = bGuaranteed;
    }
    ~Asura_Network_MessageBuffer() { delete[] m_pcBuffer; }
    void AddMessage(const Asura_Message *pxMsg);
    void Flush();

private:
    void SendMessageToMyDestination(const Asura_Message *pxMessage)
    {
        if (m_iDestination == Dest_Server)
            Asura_Network::Platform_SendMessageToServer(pxMessage);
        else
            Asura_Network::Platform_SendMessageToClientMachine(pxMessage, m_iDestination);
    }

    char *m_pcBuffer;                                        // 0x00
    unsigned int m_uPosition;                                // 0x04
    unsigned int m_uMsgCount;                                // 0x08
    int m_iDestination;                                      // 0x0C
    bool m_bGuaranteed;                                      // 0x10
};

// Every machine's two message buffers.
class Asura_Network_MessageBuffer_Manager {
public:
    enum { MSG_NOT_GUARANTEED = 0, MSG_GUARANTEED = 1, MSG_NUM_BUFFERS_PER_MACHINE = 2 };

    Asura_Network_MessageBuffer_Manager(int iNumMachines)
    {
        m_paxBufferArray[MSG_NOT_GUARANTEED] = new Asura_Network_MessageBuffer *[iNumMachines];
        m_paxBufferArray[MSG_GUARANTEED] = new Asura_Network_MessageBuffer *[iNumMachines];
        for (int i = 0; i < iNumMachines; i++) {
            m_paxBufferArray[MSG_NOT_GUARANTEED][i] = new Asura_Network_MessageBuffer(i, false);
            m_paxBufferArray[MSG_GUARANTEED][i] = new Asura_Network_MessageBuffer(i, true);
        }
        m_iNumMachines = iNumMachines;
    }
    ~Asura_Network_MessageBuffer_Manager()
    {
        for (int i = 0; i < m_iNumMachines; i++) {
            delete m_paxBufferArray[MSG_GUARANTEED][i];
            delete m_paxBufferArray[MSG_NOT_GUARANTEED][i];
        }
        delete[] m_paxBufferArray[MSG_GUARANTEED];
        delete[] m_paxBufferArray[MSG_NOT_GUARANTEED];
    }
    void AddMessage(const Asura_Message *pxMsg, int iMachine)
    {
        m_paxBufferArray[pxMsg->m_bGuaranteed][iMachine]->AddMessage(pxMsg);
    }
    void FlushAll()
    {
        for (int i = 0; i < m_iNumMachines; i++) {
            m_paxBufferArray[MSG_NOT_GUARANTEED][i]->Flush();
            m_paxBufferArray[MSG_GUARANTEED][i]->Flush();
        }
    }

private:
    Asura_Network_MessageBuffer **m_paxBufferArray[MSG_NUM_BUFFERS_PER_MACHINE];   // 0x00
    int m_iNumMachines;                                                             // 0x08
};

// The handle lists' destructors and ReleaseHandle are defined here, as in Asura_Corona_System.cpp.
inline Asura_Tracking_Handle_List::~Asura_Tracking_Handle_List() {}
inline Asura_Handle_List::~Asura_Handle_List() { delete[] List; }
inline void Asura_Tracking_Handle_List::ReleaseHandle(int handle)
{
    for (int i = 0; i < Position; ++i)
        if (List[i] == handle) {
            List[i] = List[--Position];
            List[Position] = handle;
            return;
        }
}
inline void Asura_Handle_List::ReleaseHandle(int handle)
{
    if (Position > 0 && handle != -1)
        List[--Position] = handle;
}

// One received message waiting in the queue.
struct Asura_Network_MessageQueueNode {
    Asura_Message *m_pxMessage;
    Asura_Network_MessageQueueNode *m_pxNext;
};

// Received-message queue, plus the shared buffer one created message's payload may use.
static Asura_Network_MessageQueueNode *g_pxMessageQueue;
static Asura_Network_MessageQueueNode *g_pxMessageQueueLast;
static void *g_pMessageData;
static char g_acMessageDataBuffer[1024];

wchar_t Asura_Network::s_awcHostName[16] = L"host";
float Asura_Network::s_fTimeSinceLastClientUpdates;
bool Asura_Network::s_bSendThisFrame;
bool Asura_Network::s_bExternalNetworkActive;
bool Asura_Network::s_bIsPlayingOnInternet;
bool Asura_Network::s_bServer;
bool Asura_Network::s_bDedicatedServer;
bool Asura_Network::s_bWaitingForConnection;
bool Asura_Network::s_bConnectionOkay;
bool Asura_Network::s_bReadyForMessages;
bool Asura_Network::s_bReceivedValidClientGuids;
Asura_Mempool *Asura_Network::s_pxMessagePool;
unsigned int Asura_Network::s_uMaxNumberOfPlayers;
unsigned int Asura_Network::s_uMaxNumberOfMachines;
unsigned int Asura_Network::s_uNumberOfPlayers;
Asura_Network_PlayerInfo *Asura_Network::s_pxPlayerInfo;
unsigned int Asura_Network::s_uNumberOfMachines;
ASURA_NETWORK_DISCONNECT_REASON Asura_Network::s_eReasonForDisconnection;
Asura_Network_ClientMachineStatus *Asura_Network::s_pxClientMachineStatus;
Asura_Tracking_Handle_List *Asura_Network::s_pxClientMachineHandleList;
Asura_Network_MessageHandler Asura_Network::s_pfnProject_ServerMessageHandler;
Asura_Network_MessageHandler Asura_Network::s_pfnProject_ClientMessageHandler;
Asura_Network_MessageBuffer_Manager *Asura_Network::s_pxMsgBuffManager;
unsigned int Asura_Network::s_uNextClientGuid;
unsigned int Asura_Network::s_uInitialClientGuid;
unsigned int Asura_Network::s_uNextGuidForNewClients;
Asura_Network_GuidRecycler *Asura_Network::s_pxGuidRecycler;
unsigned int Asura_Network::s_uTimeOfLastMessageReceived;

inline void Asura_Network::BufferMessageToServer(const Asura_Message *pxMessage)
{
    s_pxMsgBuffManager->AddMessage(pxMessage, 0);
}

inline void Asura_Network::BufferMessageToAllRemoteClients(const Asura_Message *pxMessage)
{
    Asura_Tracking_Handle_List *pxList = s_pxClientMachineHandleList;
    for (int i = pxList->Position - 1; i >= 0; --i) {
        int iMachine = pxList->List[i];
        if (iMachine != 0)
            s_pxMsgBuffManager->AddMessage(pxMessage, iMachine);
    }
}

inline void Asura_Network::BufferMessageToSingleClient(const Asura_Message *pxMsg, int iMachine)
{
    if (iMachine == 0)
        BufferMessageToServer(pxMsg);
    else
        s_pxMsgBuffManager->AddMessage(pxMsg, iMachine);
}

inline int Asura_Network::AddMachineToGame(const unsigned int uMaxNumberOfPlayers)
{
    int iMachine;
    s_pxClientMachineHandleList->GetNewHandle(iMachine);
    if (iMachine == -1)
        return -1;
    s_pxClientMachineStatus[iMachine].Reset();
    s_pxClientMachineStatus[iMachine].Initialise(uMaxNumberOfPlayers);
    s_uNumberOfMachines++;
    return iMachine;
}

inline void Asura_Network::FlushBufferedMessages()
{
    if (s_bExternalNetworkActive)
        s_pxMsgBuffManager->FlushAll();
}

void Asura_Network::Initialise(bool bExternalNetworkActive, bool bIsServer,
                               Asura_Network_MessageHandler pfnServerMessageHandler,
                               Asura_Network_MessageHandler pfnClientMessageHandler,
                               unsigned int uNumberOfLocalPlayers, unsigned int uMaxNumberOfPlayers,
                               unsigned int uMaxNumberOfMachines, const char *szIPAddressToConnectTo)
{
    if (uNumberOfLocalPlayers > uMaxNumberOfPlayers)
        uMaxNumberOfPlayers = uNumberOfLocalPlayers;
    unsigned int uNumberOfMachines = uMaxNumberOfMachines >= 1 ? uMaxNumberOfMachines : 1;

    s_bSendThisFrame = false;
    s_fTimeSinceLastClientUpdates = 0.0f;
    s_bReadyForMessages = false;
    s_bReceivedValidClientGuids = false;
    g_pxMessageQueue = 0;
    g_pxMessageQueueLast = 0;
    s_uNumberOfMachines = 0;
    s_eReasonForDisconnection = ASURA_NDR_NOTDISCONNECTED;
    s_uNumberOfPlayers = uNumberOfLocalPlayers;
    if (bIsServer) {
        s_uNextClientGuid = 1000;
        s_uInitialClientGuid = 1000;
        s_uNextGuidForNewClients = uNumberOfLocalPlayers + 1000;
    } else {
        s_uNextClientGuid = 999;
        s_uInitialClientGuid = 999;
        s_uNextGuidForNewClients = 999;
    }
    s_bExternalNetworkActive = bExternalNetworkActive;
    s_bServer = bIsServer;
    s_bDedicatedServer = uNumberOfLocalPlayers == 0;
    if (!bExternalNetworkActive) {
        s_uMaxNumberOfMachines = 1;
    } else {
        s_uMaxNumberOfMachines = uNumberOfMachines;
        if (s_bDedicatedServer)
            s_uMaxNumberOfMachines = uNumberOfMachines + 1;
    }
    s_uMaxNumberOfPlayers = uMaxNumberOfPlayers;
    s_pxPlayerInfo = new Asura_Network_PlayerInfo[uMaxNumberOfPlayers];
    s_pxMessagePool = new Asura_Mempool(32, 1000);
    s_pxClientMachineStatus = new Asura_Network_ClientMachineStatus[s_uMaxNumberOfMachines];
    s_pxClientMachineHandleList = new Asura_Tracking_Handle_List(s_uMaxNumberOfMachines);

    AddMachineToGame(uNumberOfLocalPlayers);

    if (bIsServer) {
        for (unsigned int uPlayer = 0; uPlayer < uNumberOfLocalPlayers; uPlayer++) {
            unsigned int uGuid = uPlayer + 1000;
            s_pxClientMachineStatus[0].AddPlayer(uGuid);
            s_pxPlayerInfo[uPlayer].m_uGuid = uGuid;
        }
    }

    s_pfnProject_ServerMessageHandler = pfnServerMessageHandler;
    s_pfnProject_ClientMessageHandler = pfnClientMessageHandler;

    if (s_bExternalNetworkActive) {
        if (s_bServer)
            s_pxMsgBuffManager = new Asura_Network_MessageBuffer_Manager(s_uMaxNumberOfMachines);
        else
            s_pxMsgBuffManager = new Asura_Network_MessageBuffer_Manager(1);
        PlatformInitialise();
        if (s_bServer) {
            if (s_bExternalNetworkActive)
                PlatformStartServer();
            s_pxGuidRecycler = new Asura_Network_GuidRecycler;
        } else {
            s_bWaitingForConnection = false;
            if (s_bExternalNetworkActive) {
                s_bWaitingForConnection = true;
                s_bConnectionOkay = false;
                PlatformStartClient(szIPAddressToConnectTo);
            }
        }
    }

    if (s_bServer) {
        s_bWaitingForConnection = false;
        s_bConnectionOkay = true;
    }
}

void Asura_Network::ResetPlayerStatus()
{
    s_uNextClientGuid = s_uInitialClientGuid;
}

void Asura_Network::Shutdown()
{
    s_bReadyForMessages = false;
    s_bSendThisFrame = false;
    s_fTimeSinceLastClientUpdates = 0.0f;
    if (s_bExternalNetworkActive) {
        FlushBufferedMessages();
        if (s_bServer) {
            if (s_bExternalNetworkActive)
                PlatformStopServer();
        } else {
            if (s_bExternalNetworkActive)
                PlatformStopClient();
        }
        PlatformShutdown();
    }

    while (g_pxMessageQueue) {
        Asura_Network_MessageQueueNode *next = g_pxMessageQueue->m_pxNext;
        DestroyMessage(g_pxMessageQueue->m_pxMessage);
        delete g_pxMessageQueue;
        g_pxMessageQueue = next;
    }
    g_pxMessageQueueLast = 0;

    delete s_pxMessagePool;
    s_pxMessagePool = 0;
    delete[] s_pxPlayerInfo;
    s_pxPlayerInfo = 0;
    delete[] s_pxClientMachineStatus;
    s_pxClientMachineStatus = 0;
    delete s_pxClientMachineHandleList;
    s_pxClientMachineHandleList = 0;
    if (s_bExternalNetworkActive) {
        delete s_pxMsgBuffManager;
        s_pxMsgBuffManager = 0;
    }
    delete s_pxGuidRecycler;
    s_pxGuidRecycler = 0;
    s_pfnProject_ClientMessageHandler = 0;
    s_pfnProject_ServerMessageHandler = 0;
}

void Asura_Network::StartGame()
{
    s_fTimeSinceLastClientUpdates = 0.1f;
    s_bSendThisFrame = true;
    if (!s_bServer) {
        while (!s_bReceivedValidClientGuids) {
            Update();
            Asura_Timers::HandlePrimaryTimer();
        }
    }
    s_bReadyForMessages = true;
    Platform_StartGame();
}

void Asura_Network::Update()
{
    if (!IsNetworkInitialised())
        return;
    s_bSendThisFrame = true;
    if (!s_bExternalNetworkActive)
        return;

    PlatformUpdate();
    Platform_LockMessageQueue();
    unsigned int uNumberOfMessages = 0;
    if (g_pxMessageQueue && !s_pfnProject_ServerMessageHandler) {
        float fEarliest = 1e30f;
        Asura_Network_MessageQueueNode *pxMsgNode = g_pxMessageQueue;
        while (pxMsgNode) {
            const Asura_Message *pxMessage = pxMsgNode->m_pxMessage;
            if (!pxMessage->m_bGuaranteed || !Asura_Timers::HasServerAbsoluteTimeBeenSynchronised()) {
                if (pxMessage->SentTime < fEarliest)
                    fEarliest = pxMessage->SentTime;
            }
            pxMsgNode = pxMsgNode->m_pxNext;
        }
        if (fEarliest != 1e30f)
            Asura_Timers::UpdateServerAbsoluteTime(fEarliest, GetLatency(), false);
    }
    Asura_Network_MessageQueueNode *pxMsgNode = g_pxMessageQueue;
    while (pxMsgNode) {
        Asura_Network_MessageQueueNode *pxNext = pxMsgNode->m_pxNext;
        Send(pxMsgNode->m_pxMessage, true, false);
        delete g_pxMessageQueue;
        g_pxMessageQueue = pxNext;
        pxMsgNode = pxNext;
        uNumberOfMessages++;
    }
    g_pxMessageQueueLast = 0;
    Platform_UnlockMessageQueue();
    if (uNumberOfMessages)
        s_uTimeOfLastMessageReceived = Asura_Timers::s_uMilliSecondsSinceStart;
}

void Asura_Network::EndOfFrameUpdate()
{
    if (s_bSendThisFrame) {
        s_fTimeSinceLastClientUpdates = 0.0f;
        if (s_bServer)
            Asura_Entity_System::GetClientUpdates(true);
        FlushBufferedMessages();
        s_bSendThisFrame = false;
    } else if (s_bServer) {
        Asura_Entity_System::GetClientUpdates(false);
    }
    Platform_EndOfFrame();
}

void Asura_Network::BeginClientToServerUpdates()
{
}

void Asura_Network::EndClientToServerUpdates()
{
}

void Asura_Network::Send(Asura_Message *pxMsg, bool bDestroyMsg, bool bSetSentTime)
{
    if (bSetSentTime)
        pxMsg->SentTime = Asura_Timers::GetServerAbsoluteTime();
    switch (pxMsg->To) {
    case ASURA_GUID_SERVER:
        if (s_bServer)
            ServerMessageHandler(pxMsg);
        else if (s_bExternalNetworkActive)
            BufferMessageToServer(pxMsg);
        break;
    case ASURA_GUID_CLIENT:
        ClientMessageHandler(pxMsg);
        break;
    case ASURA_GUID_ALL_PLAYERS:
        Asura_Entity_System::DeliverMessageToAllPlayers(pxMsg);
        if (s_bServer && s_bExternalNetworkActive)
            BufferMessageToAllRemoteClients(pxMsg);
        break;
    case ASURA_GUID_OTHER_PLAYERS:
        Asura_Entity_System::DeliverMessageToOtherPlayers(pxMsg);
        if (s_bServer && s_bExternalNetworkActive)
            BufferMessageToAllRemoteClients(pxMsg);
        break;
    case ASURA_GUID_MY_CLIENT_ENTITIES:
        if (s_pfnProject_ClientMessageHandler)
            Asura_Entity_System::DeliverMessageToClientEntity(pxMsg);
        if (s_bServer && s_bExternalNetworkActive)
            BufferMessageToAllRemoteClients(pxMsg);
        break;
    case ASURA_GUID_ALL_MACHINES:
        pxMsg->To = ASURA_GUID_SERVER;
        ServerMessageHandler(pxMsg);
        // fall through
    case ASURA_GUID_ALL_CLIENTMACHINES:
        pxMsg->To = ASURA_GUID_CLIENT;
        BufferMessageToAllRemoteClients(pxMsg);
        if (s_pfnProject_ClientMessageHandler) {
            Send(pxMsg, true, false);
            return;
        }
        break;
    case ASURA_GUID_ALL_OTHER_CLIENTMACHINES:
        pxMsg->To = ASURA_GUID_CLIENT;
        if (s_bExternalNetworkActive)
            BufferMessageToAllRemoteClients(pxMsg);
        break;
    case ASURA_GUID_OTHER_PLAYERS_CLIENTMACHINES: {
        pxMsg->To = ASURA_GUID_CLIENT;
        Asura_Tracking_Handle_List *pxList = s_pxClientMachineHandleList;
        for (int i = pxList->Position - 1; i >= 0; --i) {
            int iMachine = pxList->List[i];
            if (iMachine != 0 && !s_pxClientMachineStatus[iMachine].DoesMachineHavePlayer(pxMsg->From))
                BufferMessageToSingleClient(pxMsg, iMachine);
        }
        if (s_pfnProject_ClientMessageHandler && !s_pxClientMachineStatus[0].DoesMachineHavePlayer(pxMsg->From)) {
            Send(pxMsg, true, false);
            return;
        }
        break;
    }
    case ASURA_GUID_PLAYERS_CLIENTMACHINE: {
        pxMsg->To = ASURA_GUID_CLIENT;
        bool bFoundMachine = false;
        for (int i = s_pxClientMachineHandleList->Position - 1; i >= 0; --i) {
            int iMachine = s_pxClientMachineHandleList->List[i];
            if (s_pxClientMachineStatus[iMachine].DoesMachineHavePlayer(pxMsg->From)) {
                bFoundMachine = true;
                if (iMachine == 0) {
                    Send(pxMsg, true, false);
                    return;
                }
                BufferMessageToSingleClient(pxMsg, iMachine);
                break;
            }
        }
        if (!bFoundMachine) {
            static unsigned int ls_uLastConsoleMsgTime;
            if (Asura_Timers::s_uMilliSecondsSinceStart > ls_uLastConsoleMsgTime + 300000) {
                ls_uLastConsoleMsgTime = Asura_Timers::s_uMilliSecondsSinceStart;
                Asura_CommandConsole::Printf(L"client machine with Guid %d does not exist. Known machines (%d) have players:-",
                                             pxMsg->From, s_uNumberOfMachines);
                Asura_Tracking_Handle_List *pxList = s_pxClientMachineHandleList;
                for (int i = pxList->Position - 1; i >= 0; --i) {
                    int iMachine = pxList->List[i];
                    const Asura_Network_ClientMachineStatus &xMachine = s_pxClientMachineStatus[iMachine];
                    if (xMachine.GetNumberOfPlayers())
                        Asura_CommandConsole::Printf(L"%d: %d", iMachine, xMachine.GetPlayerGuid(0));
                }
                Asura_CommandConsole::Printf(L"This message will not be displayed again for at least 5 minutes");
            }
        }
        break;
    }
    case ASURA_GUID_PLAYER:
        if (!s_bServer) {
            BufferMessageToServer(pxMsg);
            break;
        }
        for (int i = s_pxClientMachineHandleList->Position - 1; i >= 0; --i) {
            int iMachine = s_pxClientMachineHandleList->List[i];
            if (s_pxClientMachineStatus[iMachine].DoesMachineHavePlayer(pxMsg->From)) {
                if (iMachine == 0) {
                    pxMsg->To = pxMsg->From;
                    Asura_Entity_System::DeliverMessageToPlayerEntity(pxMsg);
                } else {
                    pxMsg->To = ASURA_GUID_PLAYER_ONTHISMACHINE;
                    BufferMessageToSingleClient(pxMsg, iMachine);
                }
                break;
            }
        }
        break;
    case ASURA_GUID_PLAYER_ONTHISMACHINE:
        pxMsg->To = pxMsg->From;
        Asura_Entity_System::DeliverMessageToPlayerEntity(pxMsg);
        break;
    default:
        if (s_bServer)
            Asura_Entity_System::DeliverMessageToServerEntity(pxMsg);
        else
            BufferMessageToServer(pxMsg);
        break;
    }
    if (bDestroyMsg)
        DestroyMessage(pxMsg);
}

Asura_Message *Asura_Network::DuplicateMessage(const Asura_Message *pxSrcMsg, bool bPointToExistingData)
{
    const void *pData = pxSrcMsg->m_pData;
    unsigned int uDataSize = pxSrcMsg->m_uDataSize;
    Asura_Message *pxNewMsg = CreateMessage(pxSrcMsg->m_usMsgID, uDataSize, pxSrcMsg->m_usEntityClassification,
                                            bPointToExistingData ? pData : 0);
    if (!pxNewMsg)
        return 0;
    pxNewMsg->To = pxSrcMsg->To;
    pxNewMsg->From = pxSrcMsg->From;
    pxNewMsg->SentTime = pxSrcMsg->SentTime;
    pxNewMsg->m_bGuaranteed = pxSrcMsg->m_bGuaranteed;
    if (uDataSize && !bPointToExistingData)
        memcpy(pxNewMsg->m_pData, pxSrcMsg->m_pData, uDataSize);
    return pxNewMsg;
}

void Asura_Network::Forward(const Asura_Message *pxMessage, unsigned int uTo, unsigned int uFrom, bool bForceUseGuaranteed)
{
    if (!pxMessage)
        return;
    Asura_Message *pxNewMsg = DuplicateMessage(pxMessage, false);
    if (!pxNewMsg)
        return;
    pxNewMsg->To = uTo;
    pxNewMsg->m_bIsForwarded = true;
    if (uFrom != 999)
        pxNewMsg->From = uFrom;
    if (bForceUseGuaranteed)
        pxNewMsg->m_bGuaranteed = bForceUseGuaranteed;
    Send(pxNewMsg, true, true);
}

void Asura_Network::SendToSpecificMachine(Asura_Message *pxMsg, unsigned int uClientGuid)
{
    if (uClientGuid == ASURA_GUID_UNREGISTERED) {
        Send(pxMsg, true, true);
        return;
    }
    int iMachine = GetMachineForPlayer(uClientGuid, false);
    if (iMachine != -1) {
        pxMsg->SentTime = Asura_Timers::GetServerAbsoluteTime();
        if (iMachine == 0)
            Asura_Entity_System::DeliverMessageToClientEntity(pxMsg);
        else
            BufferMessageToSingleClient(pxMsg, iMachine);
    }
    DestroyMessage(pxMsg);
}

Asura_Message *Asura_Network::CreateMessage(unsigned short messageID, unsigned int dataSize,
                                            unsigned short usEntityClassification, const void *pData)
{
    if (!s_pxMessagePool)
        return 0;
    Asura_Message *m = (Asura_Message *)s_pxMessagePool->Allocate();
    if (m) {
        m->To = ASURA_GUID_UNREGISTERED;
        m->From = ASURA_GUID_UNREGISTERED;
        m->m_usMsgID = messageID;
        m->m_usEntityClassification = usEntityClassification;
        m->m_uDataSize = dataSize;
        m->m_bAllocatedOwnData = false;
        if (dataSize) {
            if (pData) {
                m->m_pData = (void *)pData;
            } else {
                if (!g_pMessageData && dataSize <= 1024)
                    pData = g_pMessageData = g_acMessageDataBuffer;
                else
                    pData = new char[dataSize];
                m->m_pData = (void *)pData;
                if (m->m_pData) {
                    m->m_bAllocatedOwnData = true;
                } else {
                    DestroyMessage(m);
                    return 0;
                }
            }
        } else {
            m->m_pData = 0;
        }
        m->m_bGuaranteed = false;
        m->m_bIsForwarded = false;
    }
    return m;
}

void Asura_Network::DestroyMessage(Asura_Message *message)
{
    if (message->m_bAllocatedOwnData) {
        if (g_pMessageData == message->m_pData)
            g_pMessageData = 0;
        else
            delete[] (char *)message->m_pData;
    }
    s_pxMessagePool->Deallocate(message);
}

unsigned int Asura_Network::GetClientID()
{
    if (s_bDedicatedServer)
        return 999;
    return s_uInitialClientGuid;
}

unsigned int Asura_Network::GetNewClientGuid(unsigned int uMachineNumber)
{
    unsigned int uGuid = ASURA_GUID_UNREGISTERED;
    if (uMachineNumber == 0)
        return s_uNextClientGuid++;
    if (s_pfnProject_ServerMessageHandler) {
        if (s_uNextGuidForNewClients > 1031 && s_pxGuidRecycler)
            uGuid = s_pxGuidRecycler->Get();
        if (uGuid == ASURA_GUID_UNREGISTERED)
            uGuid = s_uNextGuidForNewClients++;
    }
    return uGuid;
}

float Asura_Network::GetLatency()
{
    if (IsNetworkInitialised())
        return Platform_GetLatency();
    return 0.0f;
}

int Asura_Network::GetMachineForPlayer(unsigned int uPlayerGUID, bool bIncludeBots)
{
    int iMachineHandle = -1;
    if (IsNetworkInitialised() && s_pfnProject_ServerMessageHandler) {
        for (int i = s_pxClientMachineHandleList->Position - 1; i >= 0; --i) {
            int iMachine = s_pxClientMachineHandleList->List[i];
            if (s_pxClientMachineStatus[iMachine].DoesMachineHavePlayer(uPlayerGUID)) {
                iMachineHandle = iMachine;
                break;
            }
        }
        if (iMachineHandle == -1 && bIncludeBots && Project_IsBotConnected(uPlayerGUID))
            iMachineHandle = 0;
    }
    return iMachineHandle;
}

bool Asura_Network::ConsoleCmd_ListPlayers(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"Displays a list of connected players and their IDs.");
        return true;
    }
    if (s_uNumberOfPlayers) {
        for (unsigned int u = 0; u < s_uNumberOfPlayers; u++)
            Asura_CommandConsole::Printf(L"  %6u %s", s_pxPlayerInfo[u].m_uGuid, s_awcHostName);
    } else {
        Asura_CommandConsole::Printf(L"No players connected.");
    }
    return true;
}

bool Asura_Network::ConsoleCmd_RemovePlayer(const wchar_t *wszArgs, bool bHelp, bool bConfirmed)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"Removes the specified player from the game. You may use either the");
        Asura_CommandConsole::Printf(L"player's name or their ID. IDs are listed by the ListPlayers command.");
        Asura_CommandConsole::Printf(L"IDs are checked before names. Prefix the ID with a # symbol to skip");
        Asura_CommandConsole::Printf(L"checking names.");
        return true;
    }
    if (s_bServer) {
        unsigned int uGuid = Console_GetGUIDFromInput(wszArgs);
        if (uGuid != ASURA_GUID_UNREGISTERED) {
            if (GetMachineForPlayer(uGuid, false) == 0)
                Asura_CommandConsole::Printf(L"Can't kick players playing on server machine.");
            else if (bConfirmed)
                Asura_CommandConsole::Printf(L"Removing %s (#%u)...", wszArgs, uGuid);
        }
    } else {
        Asura_CommandConsole::Printf(L"Only the host can remove players.");
    }
    return true;
}

bool Asura_Network::ConsoleCmd_NetStats(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"Shows network statistics");
        return true;
    }
    Asura_CommandConsole::Printf(L"-----------------------------------------------");
    Asura_CommandConsole::Printf(L"- NETSTATS                                    -");
    Asura_CommandConsole::Printf(L"-----------------------------------------------");
    Asura_CommandConsole::Printf(L"- Players       : %u", s_uNumberOfPlayers);
    float fLatency = GetLatency();
    Asura_CommandConsole::Printf(L"- Latency       : %d ms.", (int)fLatency);
    Asura_CommandConsole::Printf(L"- Loss          : %.1f %%.", fLatency);
    Asura_CommandConsole::Printf(L"- Sending       : %d (max %d) bytes/sec.", 0, 0);
    Asura_CommandConsole::Printf(L"- Receiving     : %d (max %d) bytes/sec.", 0, 0);
    Asura_CommandConsole::Printf(L"-----------------------------------------------");
    return true;
}

unsigned int Asura_Network::Console_GetGUIDFromInput(const wchar_t *wszInput)
{
    bool bIDOnly = wszInput[0] == L'#';
    const wchar_t *pwc = bIDOnly ? wszInput + 1 : wszInput;
    unsigned int uIDGuid = 0;
    for (; *pwc >= L'0' && *pwc <= L'9'; pwc++)
        uIDGuid = uIDGuid * 10 + (*pwc - L'0');
    if (*pwc || GetMachineForPlayer(uIDGuid, true) == -1)
        uIDGuid = ASURA_GUID_UNREGISTERED;
    unsigned int uNameGuid = ASURA_GUID_UNREGISTERED;
    if (!bIDOnly) {
        const wchar_t *pwcName = s_awcHostName;
        for (pwc = wszInput; *pwc && *pwc == *pwcName; pwc++)
            pwcName++;
        if (*pwc == *pwcName)
            uNameGuid = s_uInitialClientGuid;
    }
    if (uIDGuid == ASURA_GUID_UNREGISTERED && uNameGuid == ASURA_GUID_UNREGISTERED) {
        Asura_CommandConsole::Printf(L"Invalid player name/ID.");
        return 999;
    }
    if (uIDGuid != ASURA_GUID_UNREGISTERED && uNameGuid != ASURA_GUID_UNREGISTERED && uIDGuid != uNameGuid) {
        Asura_CommandConsole::Printf(L"There's both a name and an ID for '%s'. Use either ", wszInput);
        Asura_CommandConsole::Printf(L"'RemovePlayer #%i' or 'RemovePlayer #%i' to resolve.", uIDGuid, uNameGuid);
        return 999;
    }
    return uIDGuid != ASURA_GUID_UNREGISTERED ? uIDGuid : uNameGuid;
}

char *Asura_Network::GetEntityClassificationDesc(unsigned short usEntityClassification)
{
    static char acBuffer[6];
    Asura_PrintfToBfr(acBuffer, "%u", 6, true, usEntityClassification);
    return acBuffer;
}

void Asura_Network_MessageBuffer::AddMessage(const Asura_Message *pxMsg)
{
    if (m_iDestination >= Dest_Client1) {
        bool bShouldSend = false;
        Asura_Network_ClientMachineStatus *pxMachine = &Asura_Network::s_pxClientMachineStatus[m_iDestination];
        unsigned int uNumPlayers = pxMachine->GetNumberOfPlayers();
        for (unsigned int u = 0; u < uNumPlayers; u++) {
            if (Asura_Network::Project_ShouldMessageBeSentToClient(pxMsg, pxMachine->GetPlayerGuid(u))) {
                bShouldSend = true;
                break;
            }
        }
        if (!bShouldSend)
            return;
    }
    if (!Asura_Core::IsMainThread()) {
        SendMessageToMyDestination(pxMsg);
        return;
    }
    if (pxMsg->m_uDataSize + sizeof(Asura_MessageHeader) > 1266) {
        SendMessageToMyDestination(pxMsg);
        return;
    }
    unsigned int uBytesUsed = Asura_MessagePacking::PackMessageToBuffer((unsigned char *)m_pcBuffer + m_uPosition,
                                                                        1266 - m_uPosition, *pxMsg);
    if (!uBytesUsed) {
        Flush();
        uBytesUsed = Asura_MessagePacking::PackMessageToBuffer((unsigned char *)m_pcBuffer, 1266, *pxMsg);
    }
    if (uBytesUsed) {
        m_uPosition += uBytesUsed;
        m_uMsgCount++;
    }
}

void Asura_Network_MessageBuffer::Flush()
{
    if (!m_uPosition)
        return;
    Asura_Message *pxMsg;
    if (m_uMsgCount > 1) {
        pxMsg = Asura_Network::CreateMessage(ASURA_MSG_PACKEDMESSAGES, m_uPosition, 0, m_pcBuffer);
        if (pxMsg)
            pxMsg->From = !Asura_Network::s_pfnProject_ServerMessageHandler;
    } else {
        Asura_MessageHeader xMsgHdr;
        const void *pMsgData = Asura_MessagePacking::UnpackBufferToMessageHeader(m_pcBuffer, xMsgHdr);
        pxMsg = Asura_Network::CreateMessage(xMsgHdr.m_usMsgID, xMsgHdr.m_uDataSize, xMsgHdr.m_usEntityClassification,
                                             pMsgData);
        if (pxMsg) {
            pxMsg->To = xMsgHdr.m_uToGuid;
            pxMsg->From = xMsgHdr.m_uFromGuid;
            pxMsg->SentTime = xMsgHdr.m_fSentTime;
        }
    }
    if (pxMsg) {
        if (m_bGuaranteed)
            pxMsg->UseGuaranteedDelivery();
        SendMessageToMyDestination(pxMsg);
        Asura_Network::DestroyMessage(pxMsg);
    }
    m_uPosition = 0;
    m_uMsgCount = 0;
}
