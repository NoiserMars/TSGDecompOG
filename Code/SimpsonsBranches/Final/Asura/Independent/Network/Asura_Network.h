#ifndef ASURA_NETWORK_H
#define ASURA_NETWORK_H
class Asura_Message;
class Asura_Mempool;
// Handler the network passes each received message to.
typedef void (*Asura_Network_MessageHandler)(const Asura_Message *);
// Why a connection ended; the project adds its own reasons from ASURA_NDR_START_PROJECT_REASONS.
enum ASURA_NETWORK_DISCONNECT_REASON {
    ASURA_NDR_NOTDISCONNECTED = 0, ASURA_NDR_UNKNOWN = 1, ASURA_NDR_SERVERQUIT = 2, ASURA_NDR_SERVERKICK = 3,
    ASURA_NDR_VOTED = 4, ASURA_NDR_CHECKSUM = 5, ASURA_NDR_CHEATING = 6, ASURA_NDR_CDKEY = 7, ASURA_NDR_SERVERFULL = 8,
    ASURA_NDR_PASSWORD = 9, ASURA_NDR_VERSION = 10, ASURA_NDR_TIMEOUT = 11, ASURA_NDR_NETWORKING_ERROR = 12,
    ASURA_NDR_SERVER_RESET = 13, ASURA_NDR_WRONG_CHALLENGE_RESPONSE = 14, ASURA_NDR_CLIENT_RESET = 15,
    ASURA_NDR_CONNECTION_DROPPED = 16, ASURA_NDR_PROFILE_LOGGED_OUT = 17, ASURA_NDR_FAILED_TO_LIST_SERVER = 18,
    ASURA_NDR_IDLE = 19, ASURA_NDR_START_PROJECT_REASONS = 100
};

// Network message payloads: valid client GUID, player connecting, player disconnecting.
class Asura_MsgData_ValidClientGuid {
public:
    unsigned int Guid;
};

class Asura_MsgData_PlayerConnected {
public:
    unsigned int PlayerGuid;
};
class Asura_MsgData_PlayerDisconnected {
public:
    unsigned int PlayerGuid;
    ASURA_NETWORK_DISCONNECT_REASON m_eReason;
};

class Asura_Tracking_Handle_List;
class Asura_Network_MessageBuffer_Manager;
class Asura_Network_GuidRecycler;
class Asura_Network_ClientMachineStatus;

// A connected player.
class Asura_Network_PlayerInfo {
public:
    unsigned int m_uGuid;
};

//-----------------------------------------------------------------------------
// Purpose: Network service (static class).
//-----------------------------------------------------------------------------
// Creates, sends, forwards and destroys messages between the server and client machines; hands received messages
// to the client and server handlers; keeps the client GUIDs and connection state. Platform_ / Project_ functions are
// the platform and project hooks.
class Asura_Network {
public:
    static void ClientMessageHandler(const Asura_Message *pxMessage); // Asura_Client.cpp
    static bool IsExternalNetworkActive(); // Asura_Cutscene_System.cpp
    static void Initialise(bool bExternalNetworkActive, bool bIsServer, Asura_Network_MessageHandler pfnServerMessageHandler, Asura_Network_MessageHandler pfnClientMessageHandler, unsigned int uNumberOfLocalPlayers, unsigned int uMaxNumberOfPlayers, unsigned int uMaxNumberOfMachines, const char *szIPAddressToConnectTo); // Asura_Network.cpp
    static void ResetPlayerStatus(); // Asura_Network.cpp
    static void Shutdown(); // Asura_Network.cpp
    static void StartGame(); // Asura_Network.cpp
    static void Update(); // Asura_Network.cpp
    static void EndOfFrameUpdate(); // Asura_Network.cpp
    static void BeginClientToServerUpdates(); // Asura_Network.cpp
    static void EndClientToServerUpdates(); // Asura_Network.cpp
    static void Send(Asura_Message *pxMsg, bool bDestroyMsg, bool bSetSentTime); // Asura_Network.cpp
    static Asura_Message* DuplicateMessage(const Asura_Message *pxSrcMsg, bool bPointToExistingData); // Asura_Network.cpp
    static void Forward(const Asura_Message *pxMessage, unsigned int uTo, unsigned int uFrom, bool bForceUseGuaranteed); // Asura_Network.cpp
    static void SendToSpecificMachine(Asura_Message *pxMsg, unsigned int uClientGuid); // Asura_Network.cpp
    static Asura_Message* CreateMessage(unsigned short messageID, unsigned int dataSize, unsigned short usEntityClassification, const void *pData); // Asura_Network.cpp
    static void DestroyMessage(Asura_Message *message); // Asura_Network.cpp
    static unsigned int GetClientID(); // Asura_Network.cpp
    static unsigned int GetNewClientGuid(unsigned int uMachineNumber); // Asura_Network.cpp
    static float GetLatency(); // Asura_Network.cpp
    static int GetMachineForPlayer(unsigned int uPlayerGUID, bool bIncludeBots); // Asura_Network.cpp
    static char* GetEntityClassificationDesc(unsigned short usEntityClassification); // Asura_Network.cpp
    // Console commands: list the players, remove one, show network stats. A player is named by name or ID.
    static bool ConsoleCmd_ListPlayers(bool bHelp);
    static bool ConsoleCmd_RemovePlayer(const wchar_t *wszArgs, bool bHelp, bool bConfirmed);
    static bool ConsoleCmd_NetStats(bool bHelp);
    static unsigned int Console_GetGUIDFromInput(const wchar_t *wszInput);
    static int AddMachineToGame(const unsigned int uMaxNumberOfPlayers);
    static void FlushBufferedMessages();
    // Queue a message for every client machine except the server's own, for one machine, or for the server.
    static void BufferMessageToServer(const Asura_Message *pxMessage);
    static void BufferMessageToAllRemoteClients(const Asura_Message *pxMessage);
    static void BufferMessageToSingleClient(const Asura_Message *pxMsg, int iMachine);
    static void PlatformInitialise(); // Asura_PlatformNetwork.cpp
    static void PlatformShutdown(); // Asura_PlatformNetwork.cpp
    static void PlatformUpdate(); // Asura_PlatformNetwork.cpp
    static void PlatformStartClient(const char *szIPAddressToConnectTo); // Asura_PlatformNetwork.cpp
    static void PlatformStopClient(); // Asura_PlatformNetwork.cpp
    static bool PlatformStartServer(); // Asura_PlatformNetwork.cpp
    static void PlatformStopServer(); // Asura_PlatformNetwork.cpp
    static void Platform_SendMessageToServer(const Asura_Message *pxMessage); // Asura_PlatformNetwork.cpp
    static void Platform_SendMessageToClientMachine(const Asura_Message *pxMessage, int iMachine); // Asura_PlatformNetwork.cpp
    static void Platform_LockMessageQueue(); // Asura_PlatformNetwork.cpp
    static void Platform_UnlockMessageQueue(); // Asura_PlatformNetwork.cpp
    static float Platform_GetLatency(); // Asura_PlatformNetwork.cpp
    static void Platform_EndOfFrame(); // Asura_PlatformNetwork.cpp
    static void Platform_StartGame(); // Asura_PlatformNetwork.cpp
    static bool Platform_ClientMessageHandler(const Asura_Message *pxMessage); // Asura_PlatformNetwork.cpp
    static bool Platform_ServerMessageHandler(const Asura_Message *pxMessage); // Asura_PlatformNetwork.cpp
    static bool Project_IsBotConnected(unsigned int uMachine); // Asura_Project_Network.cpp
    static bool Project_ShouldMessageBeSentToClient(const Asura_Message *pxMessage, unsigned int uClient); // Asura_Project_Network.cpp
    static bool Project_ShouldMessageBeHandledOnClient(const Asura_Message *pxMessage); // Asura_Project_Network.cpp
    static void ServerMessageHandler(const Asura_Message *pxMessage); // Asura_Server.cpp
    static Asura_Network_MessageHandler s_pfnProject_ServerMessageHandler;
    static bool s_bIsPlayingOnInternet;
    static Asura_Network_MessageHandler s_pfnProject_ClientMessageHandler;
private:
    // Written by the client message handler.
    static unsigned int s_uNextClientGuid;
    static unsigned int s_uInitialClientGuid;
    static bool s_bReceivedValidClientGuids;
    static ASURA_NETWORK_DISCONNECT_REASON s_eReasonForDisconnection;
    static bool s_bConnectionOkay;
public:
    static bool s_bExternalNetworkActive;
private:
    // Message pool; the network counts as initialised while it exists.
    static Asura_Mempool *s_pxMessagePool;
public:
    static bool IsNetworkInitialised() { return s_pxMessagePool != 0; }

    // Host name, time since the clients last sent their updates, network state flags.
    static wchar_t s_awcHostName[16];
    static float s_fTimeSinceLastClientUpdates;
    static bool s_bSendThisFrame;
    static bool s_bServer;
    static bool s_bDedicatedServer;
    static bool s_bWaitingForConnection;
    static bool s_bReadyForMessages;
    // Players and client machines: each machine's status, handles of the machines in the game, and per-machine buffers
    // of messages waiting to be sent.
    static unsigned int s_uMaxNumberOfPlayers;
    static unsigned int s_uMaxNumberOfMachines;
    static unsigned int s_uNumberOfPlayers;
    static Asura_Network_PlayerInfo *s_pxPlayerInfo;
    static unsigned int s_uNumberOfMachines;
    static Asura_Network_ClientMachineStatus *s_pxClientMachineStatus;
    static Asura_Tracking_Handle_List *s_pxClientMachineHandleList;
    static Asura_Network_MessageBuffer_Manager *s_pxMsgBuffManager;
    // Next GUID for a player joining later, GUIDs freed by players who left, and when a message last came in.
    static unsigned int s_uNextGuidForNewClients;
    static Asura_Network_GuidRecycler *s_pxGuidRecycler;
    static unsigned int s_uTimeOfLastMessageReceived;
};
typedef char NetworkHandlerPointerSize[sizeof(Asura_Network_MessageHandler)==4?1:-1];
#endif
