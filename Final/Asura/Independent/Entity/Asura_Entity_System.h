#ifndef ASURA_ENTITY_SYSTEM_H
#define ASURA_ENTITY_SYSTEM_H

// Updates, renders and line-of-sight tests every entity.

template <class T> class Asura_Classified_List;
template <class T> class Asura_Hashed_List;
class Asura_Entity_Client;
class Asura_Entity_Server;
class Asura_Entity_Renderable;
class Asura_LOS_InputData;
class Asura_LOS_OutputData;
class Asura_Message;
class Asura_Entity;
class Asura_Entity_PeriodicClientUpdateList;

//-----------------------------------------------------------------------------
// Purpose: Static entity service.
//-----------------------------------------------------------------------------
// Updates the client and server lists, renders the renderable list, finds the entity hit by a line of sight, hands
// out GUIDs for entities the game creates.
class Asura_Entity_System {
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void PostLoadInitialise();
    static void Update();
    static void Update(Asura_Classified_List<Asura_Entity_Client> &xClientList,
                       Asura_Classified_List<Asura_Entity_Server> &xServerList);
    // Passes a received message to the entities it's for; the server collects the clients' updates.
    static bool DeliverMessageToClientEntity(const Asura_Message *pxMessage);
    static bool DeliverMessageToServerEntity(const Asura_Message *pxMessage);
    static bool DeliverMessageToPlayerEntity(const Asura_Message *pxMessage);
    static bool DeliverMessageToAllPlayers(const Asura_Message *pxMessage);
    static bool DeliverMessageToOtherPlayers(const Asura_Message *pxMessage);
    static void GetClientUpdates(bool bSendingThisFrame);
    static void BeginRender();
    static void Render(Asura_Classified_List<Asura_Entity_Renderable> &xList);
    static void FindEntityInLOS(const Asura_LOS_InputData *pxInputData, Asura_LOS_OutputData *pxOutputData);
    // Entity created w/o a GUID gets the next free one.
    static void RegisterServerEntity(Asura_Entity *pxEntity, bool bCreatedByGame);
    static void RegisterClientEntity(Asura_Entity *pxEntity);
    // Destroyed entities wait in the destroy list until the end of the update.
    static void AddToDestroyList(Asura_Entity *pxEntity);
    static void RemoveFromDestroyList(Asura_Entity *pxEntity);
    static Asura_Entity_PeriodicClientUpdateList s_xPeriodicClientUpdateList;
    // Server entities that update their clients every frame.
    static Asura_Hashed_List<Asura_Entity_Server> s_xConstantClientUpdateList;
    static void SetNextClientGuid(unsigned int uGuid) { NextClientGuid = uGuid; }
private:
    static bool s_bAssignGuidsFromCutsceneRange;
    static unsigned int NextGameCreatedGuid;
    static unsigned int NextClientGuid;
public:
    static void RegisterGameCreatedGuid(unsigned int uGuid);
    // GUID for an entity the game creates (e.g. a spawned NPC).
    static unsigned int GetCreatedByGameGuid();
    // Project hook: delivers a message to a server entity.
    static bool (*s_pfnProjectDeliverMessageToServerEntity)(const Asura_Message *pxMessage);
private:
    // Project hook: creates a client entity from a message.
    static bool Project_ClientCreateEntity(const Asura_Message *pxMsg);
    // Creates the client entity a message is for if there's none yet.
    static bool ClientCreateEntity(const Asura_Message *pxMessage);
    // Deletes every client and server entity.
    static void DestroyAllEntities();
    // Deletes the entities waiting in the destroy list.
    static void FlushDestroyList();
};

#endif
