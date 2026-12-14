// NPC spawner. Pool of NPCs cloned from a base NPC (Chocolate Bunny or plain NPC, depending on which list holds
// the base). Active and not message-only: waits a random time between min and max spawn timers, then respawns the
// first inactive one. Messages: pool size, timers, spawn now, on/off, forward to the spawned NPCs.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_NPCSpawner.h"
#include "Simp_ServerActor_Bunny.h"
#include "Axon_Project_Brain.h"
#include "Asura_Blueprint_System.h"
#include "Asura_Entity_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Layout checks: spawned actors must match the sizes the game allocates for them.
typedef char NPCSpawnerBunnySize[sizeof(Simp_ServerActor_Bunny) == 588 ? 1 : -1];
typedef char NPCSpawnerNPCSize[sizeof(Simp_ServerActor_NPC) == 584 ? 1 : -1];

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// List ctor/dtor, same as the other entity lists.
template <> inline Asura_Hashed_List<Simp_ServerEntity_NPCSpawner>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_NPCSpawner> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_NPCSpawner>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every NPC spawner, in 16 buckets.
Asura_Hashed_List<Simp_ServerEntity_NPCSpawner> Simp_ServerEntity_NPCSpawner::s_xList(4);

// Defaults: identity orientation, zero pos, no base NPC or pool, spawn timers 5 and 3, no flags. Never updates
// clients. Picks the first random wait, starts active, joins the list.
Simp_ServerEntity_NPCSpawner::Simp_ServerEntity_NPCSpawner(unsigned int uGUID)
    : Asura_Entity_Server(uGUID), m_xOrientation(Asura_Maths::IdentityMatrix3x3), m_xPosition(Asura_Maths::ZeroVector3),
      m_uBaseNPCGuid(ASURA_GUID_UNREGISTERED), m_pxBaseNPC(0), m_uMaxSpawnedNPCs(0), m_puSpawnedNPCGuids(0), m_fMaxSpawnTimer(5.0f),
      m_fMinSpawnTimer(3.0f), m_fTimeSinceLastSpawn(0.0f), m_fTimeUntilNextSpawn(0.0f), m_uSpawnerFlags(0)
{
    Classification = SIMP_ENTITYCLASS_NPCSPAWNER;

    SetNeverUpdateClient();

    m_fTimeUntilNextSpawn = Asura_Random::GetFloat(m_fMinSpawnTimer, m_fMaxSpawnTimer);
    m_bIsActive = true;

    s_xList.AddToList(this);
}

// Frees the Guid pool and leaves the list.
Simp_ServerEntity_NPCSpawner::~Simp_ServerEntity_NPCSpawner()
{
    delete[] m_puSpawnedNPCGuids;
    s_xList.RemoveFromList(this);
}

// Creates a spawner for the GUID and fills it from the level chunk.
void Simp_ServerEntity_NPCSpawner::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_NPCSpawner *pxSpawner = new Simp_ServerEntity_NPCSpawner(uGUID);
    if (pxSpawner)
    {
        pxSpawner->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Reads chunk version, server entity record, orientation, pos, base NPC Guid, pool size + Guids, the two timers
// (then picks the first random wait), and the flags word from version 1.
void Simp_ServerEntity_NPCSpawner::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    unsigned int uVersion;
    uVersion = *(const unsigned int *)pcChunkBfr;
    pcChunkBfr += sizeof(unsigned int);

    Asura_Entity_Server::InitialiseFromChunkBuffer(pcChunkBfr);

    m_xOrientation = *(const Asura_Matrix_3x3 *)pcChunkBfr;
    pcChunkBfr += sizeof(Asura_Matrix_3x3);
    m_xPosition = *(const Asura_Vector_3 *)pcChunkBfr;
    pcChunkBfr += sizeof(Asura_Vector_3);

    m_uBaseNPCGuid = *(const unsigned int *)pcChunkBfr;
    pcChunkBfr += sizeof(unsigned int);

    m_uMaxSpawnedNPCs = *(const unsigned int *)pcChunkBfr;
    pcChunkBfr += sizeof(unsigned int);

    if (m_uMaxSpawnedNPCs)
    {
        m_puSpawnedNPCGuids = new unsigned int[m_uMaxSpawnedNPCs];
        for (unsigned int u = 0; u < m_uMaxSpawnedNPCs; ++u)
        {
            m_puSpawnedNPCGuids[u] = *(const unsigned int *)pcChunkBfr;
            pcChunkBfr += sizeof(unsigned int);
        }
    }

    m_fMaxSpawnTimer = *(const float *)pcChunkBfr;
    pcChunkBfr += sizeof(float);
    m_fMinSpawnTimer = *(const float *)pcChunkBfr;
    pcChunkBfr += sizeof(float);
    m_fTimeUntilNextSpawn = Asura_Random::GetFloat(m_fMinSpawnTimer, m_fMaxSpawnTimer);

    if (uVersion >= 1)
    {
        m_uSpawnerFlags = *(const unsigned int *)pcChunkBfr;
        pcChunkBfr += sizeof(unsigned int);
    }
}

// Saves chunk version (2), the server entity's record, orientation, position, base NPC Guid, pool size, the Guids
// if there are any, the two timers and the flags word.
void Simp_ServerEntity_NPCSpawner::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 2u;

    Asura_Entity_Server::WriteToChunkStream(xStream);

    xStream << m_xOrientation;
    xStream << m_xPosition;

    xStream << m_uBaseNPCGuid;

    unsigned int uMaxSpawnedNPCsToUse;

    uMaxSpawnedNPCsToUse = m_uMaxSpawnedNPCs;

    xStream << uMaxSpawnedNPCsToUse;

    if (uMaxSpawnedNPCsToUse && m_puSpawnedNPCGuids)
    {
        for (unsigned int u = 0; u < uMaxSpawnedNPCsToUse; ++u)
        {
            xStream << m_puSpawnedNPCGuids[u];
        }
    }

    xStream << m_fMaxSpawnTimer;
    xStream << m_fMinSpawnTimer;

    xStream << m_uSpawnerFlags;
}

// Looks the base NPC up again after a load.
void Simp_ServerEntity_NPCSpawner::PostLoadInitialise()
{
    m_pxBaseNPC = Simp_ServerActor_NPC::FindEntity(m_uBaseNPCGuid);
}

// Every handled message returns true. The rest go to the server entity.
bool Simp_ServerEntity_NPCSpawner::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID)
    {
    // New pool size. Rebuilds the Guid array and gives every slot a new actor cloned from the base NPC (a bunny if the
    // base is one), or 999 if it can't be created or the base NPC is missing.
    case SIMP_MSGID_CHANGE_NUM_MAX_SPAWNEES:
    {
        Simp_Msg_ChangeNumMaxSpawnees *pxData = (Simp_Msg_ChangeNumMaxSpawnees *)pxMessage->m_pData;

        if (pxData && pxData->m_uNumMaxNPCSpawnees != m_uMaxSpawnedNPCs)
        {
            delete[] m_puSpawnedNPCGuids;

            m_uMaxSpawnedNPCs = pxData->m_uNumMaxNPCSpawnees;
            m_puSpawnedNPCGuids = new unsigned int[m_uMaxSpawnedNPCs];

            for (unsigned int u = 0; u < m_uMaxSpawnedNPCs; ++u)
            {
                unsigned int uGuid = Asura_Entity_System::GetCreatedByGameGuid();

                bool bIsBunny = false;
                if (Simp_ServerActor_Bunny::FindEntity(m_uBaseNPCGuid))
                {
                    bIsBunny = true;
                }

                Simp_ServerEntity_Actor *pxNewActor =
                    bIsBunny ? new Simp_ServerActor_Bunny(uGuid) : new Simp_ServerActor_NPC(uGuid);

                if (pxNewActor == 0)
                {
                    m_puSpawnedNPCGuids[u] = 999;
                    continue;
                }

                Simp_ServerEntity_Actor *pxBaseActor = Simp_ServerEntity_Actor::FindEntity(m_uBaseNPCGuid);
                if (pxBaseActor == 0)
                {
                    m_puSpawnedNPCGuids[u] = 999;
                    pxNewActor->SetAsDestroyed();
                    continue;
                }

                pxNewActor->m_uActorBlueprintHashID = pxBaseActor->m_uActorBlueprintHashID;
                Asura_Blueprint *pxBlueprint = 0;
                Asura_Blueprint_System::GetBlueprint(0x3471fb4b, pxBaseActor->m_uActorBlueprintHashID, pxBlueprint);   // "Actor Blueprints"
                if (pxBlueprint)
                {
                    pxNewActor->InitialiseFromBlueprint(*pxBlueprint);
                }

                pxNewActor->SetActive(pxBaseActor->IsActive(), true);
                pxNewActor->SetIsMobable(pxBaseActor->m_bIsMobable);

                pxNewActor->SetSkinAndAnimID(pxBaseActor->GetSkinID(), 0);

                pxNewActor->m_pxBrain->m_uStartGamesceneNode = pxBaseActor->m_pxBrain->m_uStartGamesceneNode;
                pxNewActor->m_pxBrain->m_uCurrentGuardZone = pxBaseActor->m_pxBrain->m_uCurrentGuardZone;

                m_puSpawnedNPCGuids[u] = pxNewActor->Guid;
            }
        }
        return true;
    }

    // New spawn timers. The wait restarts.
    case SIMP_MSGID_CHANGE_SPAWN_TIMERS:
    {
        Simp_Msg_ChangeSpawnTimers *pxData = (Simp_Msg_ChangeSpawnTimers *)pxMessage->m_pData;

        if (pxData)
        {
            m_fMaxSpawnTimer = pxData->m_fMaxSpawnTimer;
            m_fMinSpawnTimer = pxData->m_fMinSpawnTimer;
            m_fTimeSinceLastSpawn = 0.0f;
        }
        return true;
    }

    // Spawns now if active.
    case ASURA_MSG_TRIGGER:
        if (m_bIsActive)
        {
            SpawnNPC();
        }
        return true;

    // Activates, with the wait already run out.
    case ASURA_MSG_ACTIVATE:
        m_bIsActive = true;
        m_fTimeSinceLastSpawn = 1.0e30f;
        return true;

    // Deactivates.
    case ASURA_MSG_DEACTIVATE:
        m_bIsActive = false;
        return true;

    // Forwards to every spawned actor that's active and alive.
    case SIMP_MSGID_APPLY_DAMAGE:
    case SIMP_MSGID_ALERT_TO_PLAYERS:
        for (unsigned int u = 0; u < m_uMaxSpawnedNPCs; ++u)
        {
            Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(m_puSpawnedNPCGuids[u]);
            if (pxActor && pxActor->IsActive() && !pxActor->IsDead())
            {
                Asura_Network::Forward(pxMessage, m_puSpawnedNPCGuids[u], ASURA_GUID_UNREGISTERED, false);
            }
        }
        return true;

    // Forwards to every spawned actor that exists.
    case SIMP_MSGID_SET_GUARD_ZONE:
        for (unsigned int u = 0; u < m_uMaxSpawnedNPCs; ++u)
        {
            Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(m_puSpawnedNPCGuids[u]);
            if (pxActor)
            {
                Asura_Network::Forward(pxMessage, m_puSpawnedNPCGuids[u], ASURA_GUID_UNREGISTERED, false);
            }
        }
        return true;
    }

    return Asura_Entity_Server::HandleMessage(pxMessage);
}

// No-op while message-only or inactive. Otherwise the wait runs; at the random limit the first inactive spawned
// actor respawns and a new wait starts.
void Simp_ServerEntity_NPCSpawner::Update()
{
    Asura_Entity_Server::Update();

    if (m_bOnlyTriggerByMessage || !m_bIsActive)
        return;

    m_fTimeSinceLastSpawn += Asura_Timers::GetGameTimeSlice();
    if (m_fTimeSinceLastSpawn >= m_fTimeUntilNextSpawn)
    {
        for (unsigned int u = 0; u < m_uMaxSpawnedNPCs; ++u)
        {
            Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(m_puSpawnedNPCGuids[u]);
            if (pxActor && !pxActor->IsActive())
            {
                SpawnNPC();
                u = m_uMaxSpawnedNPCs;
            }
        }

        m_fTimeSinceLastSpawn = 0.0f;
        m_fTimeUntilNextSpawn = Asura_Random::GetFloat(m_fMinSpawnTimer, m_fMaxSpawnTimer);
    }
}

// Respawns the first inactive spawned NPC at the spawner and fires event 10018.
// NOTE: the loop also notes the first dead NPC, which nothing then uses; kept as the game has it.
void Simp_ServerEntity_NPCSpawner::SpawnNPC()
{
    unsigned int uFirstDeadGuy = 0xffffffff;

    for (unsigned int u = 0; u < m_uMaxSpawnedNPCs; ++u)
    {
        Simp_ServerActor_NPC *pxNPC = Simp_ServerActor_NPC::FindEntity(m_puSpawnedNPCGuids[u]);
        if (pxNPC)
        {
            if (!pxNPC->IsActive())
            {
                m_fTimeSinceLastSpawn = 0.0f;
                pxNPC->Respawn(m_xPosition, m_xOrientation);
                SendMessagesForEvent(10018);
                return;
            }
            else if (pxNPC->IsDead())
            {
                if (uFirstDeadGuy == 0xffffffff)
                {
                    uFirstDeadGuy = u;
                }
            }
        }
    }
}
