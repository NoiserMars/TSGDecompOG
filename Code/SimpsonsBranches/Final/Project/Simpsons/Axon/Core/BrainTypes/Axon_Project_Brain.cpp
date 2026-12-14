// Game AI brain. Owns the actor's knowledge and tactical systems; behaviours come from a pool. AI messages:
// pausing, cutscenes, mob orders, movement abilities, gamescene teleports. Moves the actor by its anim each frame,
// and answers the behaviours' queries about blocking, dodging and attack ranges.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Route_Manager.h"
#include "Axon_Project_Messages.h"
#include "Axon_Behaviour_Manager.h"
#include "Axon_Project_Behaviour_Gamescene.h"
#include "Axon_Project_Behaviour_Melee.h"
#include "Axon_Project_Behaviour_Shared.h"
#include "Axon_Project_Behaviour_Guard.h"
#include "Axon_Project_Behaviour_Investigate.h"
#include "Axon_Project_Behaviour_BuddyAI.h"
#include "Axon_Project_Behaviour_FollowActor.h"
#include "Axon_Project_Behaviour_Eat.h"
#include "Axon_Project_Behaviour_EatingContestant.h"
#include "Axon_Project_Behaviour_SearchFor_Food.h"
#include "Axon_Project_BehaviourManager_Grunt.h"
#include "Axon_Project_BehaviourManager_MiniKrusty.h"
#include "Axon_Project_Behaviour_MobAction.h"
#include "Axon_Project_Behaviour_LardLad.h"
#include "Axon_Project_Behaviour_Ranged.h"
#include "Axon_Project_Behaviour_StubbornApe.h"
#include "Axon_Project_Behaviour_Selmatty.h"
#include "Axon_Project_Behaviour_LeFrench.h"
#include "Axon_Project_Behaviour_Groening.h"
#include "Axon_Project_Behaviour_Shakespeare.h"
#include "Axon_Project_Behaviour_MobFollowActor.h"
#include "Axon_Project_Behaviour_Dash.h"
#include "Axon_Project_Behaviour_Berserk.h"
#include "Axon_Project_Behaviour_Dodge.h"
#include "Axon_System.h"
#include "Asura_Scheduler.h"
#include "Asura_Callback.h"
#include "Asura_CommandConsole.h"
#include "Asura_Blueprint.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Teleport_Messages.h"
#include "Asura_Quat_Rotation.h"
#include "RVL_Mtx.h"
#include "Asura_Random.h"
#include "Asura_Physics_Object.h"
#include "Asura_mempool.h"
#include "Asura_Vector_3.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Animation.h"
#include "Asura_Entity_Renderable.h"
#include "Asura_ServerNode_GamesceneNode.h"
#include "Asura_HashedList.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerEntity_Homer.h"
#include "Simp_ServerNode_GuardZone.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_ClientActor_NPC.h"
#include "Simp_Movement_System.h"
#include "Simp_Moves.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"
#include "Simp_GUIDs.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

unsigned int Axon_Project_Brain::s_uLargestBehaviourSize;
Asura_Mempool *Axon_Project_Brain::s_pxBehaviourMempool;
bool Axon_Project_Brain::s_bRenderAIGuids;
bool Axon_Project_Brain::s_bRenderAIBehaviourStates;
bool Axon_Project_Brain::s_bRenderAIPathLines;

Axon_Project_Brain::Axon_Project_Brain(Simp_ServerEntity_Actor *pxActor)
    : Axon_Brain(pxActor->GetGuid()), m_pxMyServerActor(pxActor), m_pxMyClientActor(0), m_iKnowledgeUpdateHandle(-1),
      m_pxKnowledgeSystem(0), m_pxTacticalSystem(0), m_uCurrentTargetGuid(ASURA_GUID_UNREGISTERED), m_uCodeAnimFlags(0),
      m_uStartGamesceneNode(999), m_uCurrentGuardZone(999), m_xCurrentDestination(Asura_Maths::ZeroVector3),
      m_fMeleeBlockChance(0.0f), m_fRangedBlockChance(0.0f), m_uProjectBrainFlags(0), m_uMoveableFlags(0)
{
    m_pxTacticalSystem = new Axon_Project_Tactical_System(this);
    m_pxKnowledgeSystem = new Axon_Project_Knowledge_System(this);
    m_bUseAnimMovement = true;
    m_bCanMove = true;
    m_bFollowMovementEnabled = true;
}

Axon_Project_Brain::~Axon_Project_Brain()
{
    delete m_pxKnowledgeSystem;
    delete m_pxTacticalSystem;
}

void Axon_Project_Brain::Initialise()
{
    Axon_Brain::Initialise();
    m_pxKnowledgeSystem->Initialise();
}

void Axon_Project_Brain::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"AI.Render Actor Guids", &s_bRenderAIGuids, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"AI.Render AI Behaviour States", &s_bRenderAIBehaviourStates,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"AI.Render AI Path Lines", &s_bRenderAIPathLines, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"AI.Ladder Node Radius", &Axon_Project_Tactical_System::s_fLadderPositionThreshold, 0.1f,
                                 1.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"AI.Jump Node Radius", &Axon_Project_Tactical_System::s_fJumpPositionThreshold, 0.1f,
                                 1.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"AI.Switch Target Check Frequencey", &Axon_Project_Tactical_System::s_fSwitchTargetTime,
                                 0.5f, 10.0f, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"AI.Set Knockdown dazed timer",
                                 &Axon_Project_Tactical_System::s_fKnockdownDazedTimerNormal, 0.2f, 5.0f,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"AI.Range(squared!) to inform Allies on alerted",
                                 &Axon_Project_Tactical_System::s_fRangeSqToInformAllies, 1.0f, 100.0f,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"AI.RenderAIBehaviourStates", &s_bRenderAIBehaviourStates,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"AI.Check Nearby Threats", &Axon_Project_Tactical_System::s_bGruntCheckNearbyThreats,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"AI.Max Attackers", &Axon_Project_Tactical_System::s_iGruntMaxAttackers, 1, 10,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"AI.Waypoint Weight Route Addition",
                                 &Axon_Project_Route_Manager::s_uRouteWaypointWeightAddition, 0, 40,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"AI.Waypoint Weight Enable", &Axon_Project_Route_Manager::s_bEnableWaypointWeights,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

void Axon_Project_Brain::PostLoadInitialise()
{
    if (IsPaused() || !IsActive())
        return;
    if (!m_pxFirstBehaviour) {
        unsigned int uBehaviourManager = m_pxMyServerActor->m_uBehaviourManager;
        if (uBehaviourManager) {
            Axon_Behaviour *pxTopBehaviour = CreateBehaviour(uBehaviourManager, 0);
            if (pxTopBehaviour) {
                if (pxTopBehaviour->DoActivate()) {
                    PushBehaviour(pxTopBehaviour);
                } else {
                    pxTopBehaviour->DoDeactivate();
                    DestroyBehaviour(pxTopBehaviour);
                }
            }
        }
    }
    if (m_uStartGamesceneNode != 999) {
        Axon_Behaviour *pxFirst = m_pxFirstBehaviour;
        bool bTeleport = true;
        if (pxFirst && pxFirst->GetType() == 5)
            bTeleport = ((Axon_Project_Behaviour_Gamescene *)pxFirst)->m_eGamesceneState == 2;
        if (bTeleport) {
            Asura_Message *pxMessage =
                Asura_Network::CreateMessage(0x3e, sizeof(Axon_Msg_Gamescene_Teleport_To_Node), 0, 0);
            if (pxMessage) {
                ((Axon_Msg_Gamescene_Teleport_To_Node *)pxMessage->m_pData)->m_uNodeGuid = m_uStartGamesceneNode;
                DoHandleMessage(pxMessage);
                Asura_Network::DestroyMessage(pxMessage);
            }
        }
    }
    m_pxTacticalSystem->m_bUseCharAvoid = true;
}

void Axon_Project_Brain::Shutdown()
{
    Axon_Brain::Shutdown();
    m_pxKnowledgeSystem->Shutdown();
}

void Axon_Project_Brain::InitialiseMobMember(const unsigned int uMargeGuid)
{
    Simp_ServerEntity_Player *pxMarge;
    if (uMargeGuid == ASURA_GUID_UNREGISTERED)
        pxMarge = Simp_ServerEntity_Player::FindPlayerForMetaGUID(SIMP_GUID_MARGE_PLAYER);
    else
        pxMarge = Simp_ServerEntity_Player::FindEntity(uMargeGuid);
    if (pxMarge) {
        DestroyAllBehaviours();
        Asura_Message *pxBehaviourMessage =
            Asura_Network::CreateMessage(SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID, sizeof(Axon_Msg_Create_Behaviour_WithGuid), 0, 0);
        if (pxBehaviourMessage) {
            Axon_Msg_Create_Behaviour_WithGuid *pxData = (Axon_Msg_Create_Behaviour_WithGuid *)pxBehaviourMessage->m_pData;
            if (pxData) {
                pxData->m_uVersion = 0;
                pxData->m_uBehaviourType = 1022;
                pxData->m_uGuid = pxMarge->GetGuid();
            }
            pxBehaviourMessage->To = m_uOwnerGuid;
            pxBehaviourMessage->From = m_uOwnerGuid;
            DoHandleMessage(pxBehaviourMessage);
            Asura_Network::DestroyMessage(pxBehaviourMessage);
        }
        Asura_Message *pxAlliegienceMsg = Asura_Network::CreateMessage(SIMP_MSGID_SWITCH_ALLEGIANCE, sizeof(Simp_Msg_SwitchAllegiance), 0, 0);
        if (pxAlliegienceMsg) {
            Simp_Msg_SwitchAllegiance *pxData = (Simp_Msg_SwitchAllegiance *)pxAlliegienceMsg->m_pData;
            if (pxData) {
                pxData->m_uNewAllegiance = pxMarge->m_eAllegiance;
                for (int i = 0; i < NUM_SIMP_ALLEGIANCES; i++)
                    pxData->m_auAllegianceReaction[i] = pxMarge->m_aeAllegianceReaction[i];
            }
            pxAlliegienceMsg->To = m_uOwnerGuid;
            pxAlliegienceMsg->From = m_uOwnerGuid;
            Asura_Network::Send(pxAlliegienceMsg, true, true);
        }
        m_uCurrentGuardZone = 999;
    }
}

void Axon_Project_Brain::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Axon_Brain::ReadFromChunkStream(xStream);
    if (iVersion == 4 || iVersion == 5) {
        xStream >> m_uStartGamesceneNode;
        xStream >> m_uCurrentGuardZone;
        if (m_pxKnowledgeSystem)
            m_pxKnowledgeSystem->ReadFromChunkStream(xStream);
        if (m_pxTacticalSystem)
            m_pxTacticalSystem->ReadFromChunkStream(xStream);
        xStream >> m_uMoveableFlags;
        if (iVersion == 4)
            m_bFollowMovementEnabled = true;
    } else if (iVersion == 3) {
        xStream >> m_uStartGamesceneNode;
        xStream >> m_uCurrentGuardZone;
        if (m_pxKnowledgeSystem)
            m_pxKnowledgeSystem->ReadFromChunkStream(xStream);
        if (m_pxTacticalSystem)
            m_pxTacticalSystem->ReadFromChunkStream(xStream);
    } else if (iVersion == 2) {
        xStream >> m_uStartGamesceneNode;
        if (m_pxKnowledgeSystem)
            m_pxKnowledgeSystem->ReadFromChunkStream(xStream);
        if (m_pxTacticalSystem)
            m_pxTacticalSystem->ReadFromChunkStream(xStream);
    } else if (iVersion == 1) {
        if (m_pxKnowledgeSystem)
            m_pxKnowledgeSystem->ReadFromChunkStream(xStream);
        if (m_pxTacticalSystem)
            m_pxTacticalSystem->ReadFromChunkStream(xStream);
    } else if (iVersion == 0) {
        if (m_pxTacticalSystem)
            m_pxTacticalSystem->ReadFromChunkStream(xStream);
    }
}

void Axon_Project_Brain::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 5;
    Axon_Brain::WriteToChunkStream(xStream);
    xStream << m_uStartGamesceneNode;
    xStream << m_uCurrentGuardZone;
    if (m_pxKnowledgeSystem)
        m_pxKnowledgeSystem->WriteToChunkStream(xStream);
    if (m_pxTacticalSystem)
        m_pxTacticalSystem->WriteToChunkStream(xStream);
    xStream << m_uMoveableFlags;
}

// The pool element must hold the largest behaviour the brain can create.
#define AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(type)                                                                     \
    if (s_uLargestBehaviourSize < sizeof(type))                                                                     \
        s_uLargestBehaviourSize = sizeof(type);

void Axon_Project_Brain::DetermineLargestBehaviourSize()
{
    s_uLargestBehaviourSize = GetLargestCoreBehaviourSize();
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_Shared_GetToNewGuardPoint)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_Gamescene)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_Shared_GetToPosition)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_Shared_GetAwayFromPosition)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_Melee)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_Guard)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_BuddyAI)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_FollowActor)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_Eat)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_EatingContestant)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_SearchFor_Food)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_BehaviourManager_Grunt)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_Investigate)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_MobAction)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_BehaviourManager_MiniKrusty)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_Shared_Dazed)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_Ranged)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_MobGetTo)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_LeFrench)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_MobFollowActor)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_Dash)
    AXON_PROJECT_BRAIN_BEHAVIOUR_SIZE(Axon_Project_Behaviour_Berserk)
}

void Axon_Project_Brain::InitialiseMempools()
{
    s_pxBehaviourMempool = new Asura_Mempool(s_uLargestBehaviourSize, 128);
}

void Axon_Project_Brain::ShutdownMempools()
{
    delete s_pxBehaviourMempool;
    s_pxBehaviourMempool = 0;
}

void Axon_Project_Brain::InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint)
{
    Asura_Value xValue;
    // 0xe7fe3c13 is Asura_GetHashID("Block Melee Chance").
    if (xBlueprint.GetParameterValue(0xe7fe3c13, xValue))    // "Block Melee Chance"
        m_fMeleeBlockChance = xValue.GetFloatValue();
    if (xBlueprint.GetParameterValue(0x6b512c5a, xValue))
        m_fRangedBlockChance = xValue.GetFloatValue();
    // "Can Jump", "Can Fall", "Can Fall Far", "Can Gamescene Fire" and "Can Strafe".
    if (xBlueprint.GetParameterValue(0xf4fac67e, xValue))    // "Can Jump"
        m_bCanJump = xValue.GetBoolValue();
    if (xBlueprint.GetParameterValue(0xf4f8a9cb, xValue))    // "Can Fall"
        m_bCanFall = xValue.GetBoolValue();
    if (xBlueprint.GetParameterValue(0x11b8e342, xValue))    // "Can Fall Far"
        m_bCanFallFar = xValue.GetBoolValue();
    if (xBlueprint.GetParameterValue(0x7a26f90c, xValue))    // "Can Gamescene Fire"
        m_bCanGamesceneFire = xValue.GetBoolValue();
    if (xBlueprint.GetParameterValue(0xb0b2bf5f, xValue))    // "Can Strafe"
        m_bCanStrafe = xValue.GetBoolValue();
    m_pxKnowledgeSystem->InitialiseFromBlueprint(xBlueprint);
}

Axon_Behaviour *Axon_Project_Brain::CreateBehaviour(const unsigned int uBehaviourType, const Asura_Message *pxMessage)
{
    void *pvMemory = s_pxBehaviourMempool->Allocate();
    if (!pvMemory)
        return 0;
    Axon_Behaviour *pxBehaviour = 0;
    switch (uBehaviourType) {
    case 1:
        pxBehaviour = new (pvMemory) Axon_Behaviour_Manager_Sequential(this);
        break;
    case 2:
        pxBehaviour = new (pvMemory) Axon_Behaviour_Manager_OneOf(this);
        break;
    case 3:
        pxBehaviour = new (pvMemory) Axon_Behaviour_Manager_Random(this);
        break;
    case 4:
        pxBehaviour = new (pvMemory) Axon_Behaviour_Manager_Concurrent(this);
        break;
    case 5:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Gamescene(this);
        break;
    case 1002:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Shared_GetToNewGuardPoint(this);
        break;
    case 1003:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Shared_GetToPosition(this);
        break;
    case 1001:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Shared_GetAwayFromPosition(this);
        break;
    case 1004:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Guard(this);
        break;
    case 1000:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Melee(this);
        break;
    case 1006:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_BuddyAI(this);
        break;
    case 1007:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_FollowActor(this);
        break;
    case 1009:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_EatingContestant(this);
        break;
    case 1010:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_SearchFor_Food(this);
        break;
    case 1005:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Investigate(this);
        break;
    case 1011:
        pxBehaviour = new (pvMemory) Axon_Project_BehaviourManager_Grunt(this);
        break;
    case 1026:
        pxBehaviour = new (pvMemory) Axon_Project_BehaviourManager_MiniKrusty(this);
        break;
    case 1008:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Eat(this);
        break;
    case 1012:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Shared_Dazed(this);
        break;
    case 1013:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_MobAction(this);
        break;
    case 1014:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_LardLad(this);
        break;
    case 1015:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Ranged(this);
        break;
    case 1016:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_StubbornApe(this);
        break;
    case 1017:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_MobGetTo(this);
        break;
    case 1018:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Selmatty(this);
        break;
    case 1019:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_LeFrench(this);
        break;
    case 1020:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Groening(this);
        break;
    case 1021:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Shakespeare(this);
        break;
    case 1022:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_MobFollowActor(this);
        break;
    case 1023:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Dash(this);
        break;
    case 1024:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Berserk(this);
        break;
    case 1025:
        pxBehaviour = new (pvMemory) Axon_Project_Behaviour_Dodge(this);
        break;
    }
    if (!pxBehaviour) {
        s_pxBehaviourMempool->Deallocate(pvMemory);
    } else if (pxMessage) {
        pxBehaviour->DoHandleMessage(pxMessage, true);
    }
    return pxBehaviour;
}

void Axon_Project_Brain::DestroyBehaviour(Axon_Behaviour *&pxBehaviour)
{
    pxBehaviour->~Axon_Behaviour();
    s_pxBehaviourMempool->Deallocate(pxBehaviour);
    pxBehaviour = 0;
}

bool Axon_Project_Brain::CheckForMeleeBlocking(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation) const
{
    Axon_Behaviour *pxMelee = m_pxFirstBehaviour ? m_pxFirstBehaviour->GetChildWithType(m_pxFirstBehaviour, 1000, true) : 0;
    bool bIsStunned = m_pxMyServerActor->m_fStunTimer > 0.0f;
    if (!bIsStunned && !(pxMelee && ((Axon_Project_Behaviour_Melee *)pxMelee)->m_bIsAttacking)) {
        Asura_Vector_3 xAttackerForward(xOrientation.e13, 0.0f, xOrientation.e33);
        Asura_Matrix_3x3 xMyOrientation = *m_pxMyServerActor->GetOrientation();
        Asura_Vector_3 xMyForward(xMyOrientation.e13, 0.0f, xMyOrientation.e33);
        float fDot = xMyForward * xAttackerForward;
        Asura_Vector_3 xToAttacker = xPosition - *m_pxMyServerActor->GetPosition();
        float fDistanceSq = xToAttacker.MagnitudeSquared();
        Simp_ServerActor_NPC *pxNPC = (Simp_ServerActor_NPC *)m_pxMyServerActor;
        float fRange = 1.0f + pxNPC->m_axWeaponData[0].m_fMaxDistance;
        float fRangeSq = fRange * fRange;
        if (fDot <= -0.5f && fDistanceSq <= fRangeSq &&
            Asura_Random::GetSeededFloat(0.0f, 100.0f) <= m_fMeleeBlockChance) {
            pxNPC->SetIsBlocking(true);
            return true;
        }
    }
    return false;
}

bool Axon_Project_Brain::HandleMobOrder(const unsigned int uGuid)
{
    if (uGuid == m_uCurrentTargetGuid)
        return false;
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID, sizeof(Axon_Msg_Create_Behaviour_WithGuid), 0, 0);
    if (pxMessage) {
        Axon_Msg_Create_Behaviour_WithGuid *pxBehaviourData = (Axon_Msg_Create_Behaviour_WithGuid *)pxMessage->m_pData;
        if (pxBehaviourData)
            pxBehaviourData->m_uGuid = uGuid;
    }
    Axon_Behaviour *pxOldBehaviour = m_pxFirstBehaviour;
    if (pxOldBehaviour->GetType() == 1022) {
        Axon_Behaviour *pxOrderBehaviour = CreateBehaviour(1013, pxMessage);
        if (pxMessage)
            Asura_Network::DestroyMessage(pxMessage);
        if (pxOrderBehaviour) {
            if (pxOrderBehaviour->DoActivate()) {
                PushBehaviour(pxOrderBehaviour);
                return true;
            }
            pxOrderBehaviour->DoDeactivate();
            DestroyBehaviour(pxOrderBehaviour);
        }
    } else {
        ((Axon_Project_Behaviour *)pxOldBehaviour)->ResetState();
        pxOldBehaviour->DoHandleMessage(pxMessage, false);
        if (pxMessage)
            Asura_Network::DestroyMessage(pxMessage);
        return true;
    }
    return false;
}

void Axon_Project_Brain::ResetBehaviourState() const
{
    Axon_Behaviour *pxBehaviour = m_pxFirstBehaviour;
    if (!pxBehaviour || pxBehaviour->GetType() == 5)
        return;
    ((Axon_Project_Behaviour *)pxBehaviour)->ResetState();
}

const Asura_Collision_Object *Axon_Project_Brain::GetCollisionObject() const
{
    Asura_Physics_Object *pxPhysicsObject = m_pxMyServerActor->m_pxDynamicObject;
    if (pxPhysicsObject)
        return pxPhysicsObject->GetCollisionObject();
    return 0;
}

void Axon_Project_Brain::GetActorVelocity(Asura_Vector_3 &xLinVel) const
{
    Asura_Physics_Object *pxPhysicsObject = m_pxMyServerActor->m_pxDynamicObject;
    if (pxPhysicsObject) {
        Asura_Vector_3 xAngVel;
        pxPhysicsObject->GetVelocities(xLinVel, xAngVel);
    }
}

void Axon_Project_Brain::SetPosition(const Asura_Vector_3 &xPosition)
{
    m_pxMyServerActor->SetPosition(xPosition);
}

void Axon_Project_Brain::SetLinVelocity(const Asura_Vector_3 &xVelocity)
{
    m_pxMyServerActor->SetLinVelocity(xVelocity);
}

void Axon_Project_Brain::SetOrientation(const Asura_Euler_3 &xEuler)
{
    Asura_Matrix_3x3 xMatrix;
    xEuler.ToMatrix(xMatrix);
    m_pxMyServerActor->SetOrientation(xMatrix);
}

void Axon_Project_Brain::SetOrientation(const Asura_Matrix_3x3 &xOrientation)
{
    m_pxMyServerActor->SetOrientation(xOrientation);
}

void Axon_Project_Brain::DisableNPCCollisions(bool bSetOnOff)
{
    Asura_Physics_Object *pxPhysicsObject = m_pxMyServerActor->m_pxDynamicObject;
    pxPhysicsObject->SetIgnoreDynamicObjects(bSetOnOff);
    pxPhysicsObject->SetIgnoreExternalControlObjects(bSetOnOff);
}

void Axon_Project_Brain::SetPathFindingFlags(unsigned int &uFlags)
{
    if (m_bCanJump)
        uFlags |= 4;
    if (Simp_ClientEntity_Actor::IsPlayerCharacter(m_pxMyServerActor->m_eCharacterType))
        uFlags |= 0x10000;
    if (m_bCanFall)
        uFlags |= 1;
    if (m_bCanFallFar)
        uFlags |= 2;
}

bool Axon_Project_Brain::HandleMessage(const Asura_Message *pxMessage)
{
    bool bHandledMessage = false;
    bool bPassToBehaviours = false;
    bool bPassToKnowledge = false;
    switch (pxMessage->GetMsgID()) {
    case ASURA_MSG_ACTIVATE:
        if (!m_bActive) {
            Axon_Brain::HandleMessage(pxMessage);
            m_bPaused = false;
            if (!m_pxFirstBehaviour)
                PostLoadInitialise();
            else
                m_pxFirstBehaviour->DoActivate();
        }
        bHandledMessage = true;
        break;
    case ASURA_MSG_AXON_SET_PAUSED: {
        const Axon_Msg_Set_Paused *pxData = (const Axon_Msg_Set_Paused *)pxMessage->m_pData;
        if (pxData && !pxData->m_bPause && m_bInCutscene) {
            m_bPausedAfterCutscene = false;
            bHandledMessage = true;
        } else if (pxData && pxData->m_bPause && m_bInCutscene) {
            m_bPausedAfterCutscene = true;
            bHandledMessage = true;
        } else if (pxData && pxData->m_bPause) {
            StandStill();
        }
        break;
    }
    case ASURA_MSG_AXON_GAMESCENE_TELEPORT_TO_NODE: {
        const Axon_Msg_Gamescene_Teleport_To_Node *pxData = (const Axon_Msg_Gamescene_Teleport_To_Node *)pxMessage->m_pData;
        if (pxData) {
            Asura_ServerNode_GamesceneNode *pxNode =
                FindAttractorParent(Asura_ServerNode_GamesceneNode::s_xGamesceneNodeList, pxData->m_uNodeGuid);
            if (pxNode) {
                Asura_Message *pxTeleportMsg = Asura_Network::CreateMessage(0x88, sizeof(Asura_Message_Teleport), 0, 0);
                if (pxTeleportMsg) {
                    Asura_Message_Teleport *pxTeleportData = (Asura_Message_Teleport *)pxTeleportMsg->m_pData;
                    if (pxTeleportData) {
                        pxTeleportData->m_xOrientation.FromEuler(pxNode->m_xOrientation);
                        pxTeleportData->m_xPosition = pxNode->m_xPosition;
                    }
                    pxTeleportMsg->To = m_pxMyServerActor->GetGuid();
                    pxTeleportMsg->From = m_uOwnerGuid;
                    Asura_Network::Send(pxTeleportMsg, true, true);
                }
            }
        }
        break;
    }
    case SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID: {
        const Axon_Msg_Create_Behaviour_WithGuid *pxData = (const Axon_Msg_Create_Behaviour_WithGuid *)pxMessage->m_pData;
        if (pxData) {
            Axon_Behaviour *pxBehaviour = CreateBehaviour(pxData->m_uBehaviourType, pxMessage);
            if (pxBehaviour) {
                if (pxBehaviour->DoActivate()) {
                    PushBehaviour(pxBehaviour);
                } else {
                    pxBehaviour->DoDeactivate();
                    DestroyBehaviour(pxBehaviour);
                }
            }
        }
        return true;
    }
    case SIMP_MSGID_FOLLOW_ACTOR: {
        Axon_Behaviour *pxBehaviour = m_pxFirstBehaviour;
        const Axon_Msg_Create_Behaviour_WithGuid *pxData = (const Axon_Msg_Create_Behaviour_WithGuid *)pxMessage->m_pData;
        if (pxBehaviour && pxData) {
            if (pxBehaviour->GetType() == 1022) {
                ((Axon_Project_Behaviour_MobFollowActor *)pxBehaviour)->m_uActorToFollowGuid = pxData->m_uGuid;
            } else {
                for (Axon_Behaviour *pxChild = pxBehaviour->m_pxStackChild; pxChild; pxChild = pxChild->m_pxStackChild) {
                    if (pxChild->GetType() == 1022) {
                        ((Axon_Project_Behaviour_MobFollowActor *)pxChild)->m_uActorToFollowGuid = pxData->m_uGuid;
                        return true;
                    }
                }
            }
        }
        return true;
    }
    case SIMP_MSGID_SET_GUARD_ZONE: {
        const unsigned int *puGuardZone = (const unsigned int *)pxMessage->m_pData;
        if (puGuardZone)
            m_uCurrentGuardZone = *puGuardZone;
        bHandledMessage = true;
        bPassToBehaviours = true;
        break;
    }
    case SIMP_MSGID_SET_MOVEABLE: {
        bool bInHitReaction = false;
        if (m_pxMyClientActor) {
            Simp_Move *pxMove = m_pxMyClientActor->m_pxMovementSystem->m_pxCurrentMove;
            if (pxMove) {
                unsigned int uHash = pxMove->m_uHash;
                if (uHash == 0xea7a582c || uHash == 0xc7774864 || uHash == 0xc6bf102b || uHash == 0x415eed4a ||    // "Simp_NPC_Move_LadderEnter", "Simp_NPC_Move_LadderClimbUp", "Simp_NPC_Move_LadderClimbDown", "Simp_NPC_Move_LadderExit"
                    uHash == 0x41607400 || uHash == 0xfbdb8c87)    // "Simp_NPC_Move_LadderIdle", "Simp_NPC_Move_LadderSlideStop"
                    bInHitReaction = true;
            }
        }
        const Axon_Msg_Set_Moveable *pxData = (const Axon_Msg_Set_Moveable *)pxMessage->m_pData;
        if (pxData && !bInHitReaction) {
            m_bCanMove = pxData->m_bCanMove;
            m_bCanStationaryFire = pxData->m_bCanStationaryFire;
        }
        bHandledMessage = true;
        break;
    }
    case SIMP_MSGID_SET_FOLLOW_MOVEMENT_ENABLED: {
        const Axon_Msg_Set_Brain_Flag *pxData = (const Axon_Msg_Set_Brain_Flag *)pxMessage->m_pData;
        if (pxData)
            m_bFollowMovementEnabled = pxData->m_bFlag;
        bHandledMessage = true;
        break;
    }
    case SIMP_MSGID_ALERT_TO_PLAYERS:
    case SIMP_MSGID_INFORM_ALLIES_ABOUT_TARGET:
        bPassToKnowledge = true;
        break;
    case SIMP_MSGID_SET_IGNORE_ATTRACTORS: {
        const Axon_Msg_Set_Brain_Flag *pxData = (const Axon_Msg_Set_Brain_Flag *)pxMessage->m_pData;
        if (pxData)
            m_bIgnoreAttractors = pxData->m_bFlag;
        bHandledMessage = true;
        break;
    }
    case ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_PULSE:
        if (m_bIgnoreAttractors)
            bHandledMessage = true;
        break;
    case ASURA_MSG_AXON_GAMESCENE_LEAVE_GAMESCENE_AI:
    case ASURA_MSG_AXON_GAMESCENE_LEAVE_NODE_IF_THERE:
    case ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_CANCEL:
    case ASURA_MSG_AXON_GAMESCENE_FORCE_ACTOR_EXIT:
    case ASURA_MSG_AXON_GAMESCENE_LEAVE_NODE:
    case ASURA_MSG_AXON_GAMESCENE_ALWAYS_STOP_AT_NODE:
    case SIMP_MSGID_SET_LOOK_AT:
        if (m_pxFirstBehaviour && m_pxFirstBehaviour->GetType() == 5)
            bPassToBehaviours = true;
        else
            bHandledMessage = true;
        break;
    case SIMP_MSGID_CUTSCENE: {
        const Axon_Msg_Cutscene *pxData = (const Axon_Msg_Cutscene *)pxMessage->m_pData;
        bHandledMessage = true;
        if (pxData) {
            if (pxData->m_bCutsceneStarting) {
                m_bPausedAfterCutscene = m_bPaused;
                m_bPaused = pxData->m_bPauseBrain;
                if (m_bPaused)
                    StandStill();
                if (pxData->m_bInvisibleByCutscene)
                    m_pxMyClientActor->SetInvisibleByCutscene(true);
                m_bInCutscene = true;
            } else {
                m_bPaused = m_bPausedAfterCutscene;
                if (m_bPaused)
                    StandStill();
                if (pxData->m_bInvisibleByCutscene)
                    m_pxMyClientActor->SetInvisibleByCutscene(false);
                m_bInCutscene = false;
            }
        }
        break;
    }
    case SIMP_MSGID_REFRESH_ROUTE:
        bPassToBehaviours = true;
        bHandledMessage = true;
        break;
    }
    if (bPassToBehaviours && m_pxFirstBehaviour)
        bHandledMessage |= m_pxFirstBehaviour->DoHandleMessage(pxMessage, false);
    if (bPassToKnowledge)
        bHandledMessage |= m_pxKnowledgeSystem->HandleMessage(pxMessage);
    return bHandledMessage || Axon_Brain::HandleMessage(pxMessage);
}

void Axon_Project_Brain::DoPerFrameUpdate(const float fTimeslice)
{
    Axon_Brain::DoPerFrameUpdate(fTimeslice);
    if (IsPaused() || !IsActive())
        return;
    if (!m_pxMyClientActor)
        m_pxMyClientActor = Simp_ClientEntity_Actor::FindEntity(m_pxMyServerActor->GetGuid());
    bool bUseAnimMovement = false;
    if (m_bUseAnimMovement && m_pxMyClientActor && m_bCanMove)
        bUseAnimMovement = true;
    Axon_Behaviour *pxFirst = m_pxFirstBehaviour;
    if (pxFirst && pxFirst->GetType() == 5) {
        bUseAnimMovement = false;
        Axon_Project_Behaviour_Gamescene *pxGamescene = (Axon_Project_Behaviour_Gamescene *)pxFirst;
        if (pxGamescene->m_eGamesceneState == 1 || pxGamescene->m_bTurningToNode)
            bUseAnimMovement = true;
    }
    Asura_Vector_3 xVelocityUsed = Asura_Maths::ZeroVector3;
    if (bUseAnimMovement) {
        if (m_pxMyClientActor) {
            Simp_Movement_System *pxMovementSystem = m_pxMyClientActor->m_pxMovementSystem;
            if (pxMovementSystem && pxMovementSystem->m_pxCurrentMove) {
                m_pxTacticalSystem->RotateToOrientation(pxMovementSystem->m_xMoveOrientation, fTimeslice, -1.0f);
                if (pxMovementSystem->m_pxCurrentMove->m_bUseVelocity) {
                    m_pxMyServerActor->SetLinVelocity(pxMovementSystem->m_xMoveVelocity);
                } else {
                    m_pxMyServerActor->SetLinVelocity(Asura_Maths::ZeroVector3);
                    m_pxMyServerActor->SetPosition(pxMovementSystem->m_xMovePosition);
                }
            } else {
                Asura_Vector_3 xAnimationVelocity;
                if (m_pxMyClientActor->m_xShapeInstance.m_pxAnimation->GetVelocity(xAnimationVelocity)) {
                    Simp_ClientActor_NPC *pxClientNPC = FindAttractorParent(Simp_ClientActor_NPC::s_xList, m_pxMyClientActor->GetGuid());
                    if (pxClientNPC && pxClientNPC->m_bUseStrafeControl) {
                        float fHeading = pxClientNPC->m_fStrafeHeading;
                        float fSpeed = xAnimationVelocity.Magnitude();
                        xVelocityUsed.x = fSpeed * (float)sin(fHeading);
                        xVelocityUsed.y = 0.0f;
                        xVelocityUsed.z = fSpeed * (float)cos(fHeading);
                    } else {
                        xVelocityUsed = xAnimationVelocity * *m_pxMyServerActor->GetOrientation();
                    }
                    Simp_ServerActor_NPC *pxUs = (Simp_ServerActor_NPC *)m_pxMyServerActor;
                    if (m_pxTacticalSystem->AddAvoidanceSteering(xVelocityUsed,
                                                                   pxUs->m_bIsInMob && !pxUs->m_bMobHeadingToMobAttractor))
                        m_pxTacticalSystem->RotateToDirection(xVelocityUsed, fTimeslice, 1.0f);
                    m_pxMyServerActor->SetLinVelocity(xVelocityUsed);
                } else {
                    m_pxMyServerActor->SetLinVelocity(Asura_Maths::ZeroVector3);
                }
            }
        }
    }
    m_pxTacticalSystem->PerFrameUpdate(fTimeslice);
}

void Axon_Project_Brain::RegisterCallbacks()
{
    Axon_Brain::RegisterCallbacks();
    if (m_iKnowledgeUpdateHandle == -1) {
        Asura_Callback_Float<Axon_Project_Brain> xKnowledgeCallback(this, &Axon_Project_Brain::DoKnowledgeUpdate);
        m_iKnowledgeUpdateHandle = Axon_System::s_xKnowledgeUpdateScheduler.RegisterCallback(0.2f, &xKnowledgeCallback);
    }
}

void Axon_Project_Brain::UnregisterCallbacks()
{
    Axon_Brain::UnregisterCallbacks();
    if (m_iKnowledgeUpdateHandle != -1) {
        Axon_System::s_xKnowledgeUpdateScheduler.UnregisterCallback(GetKnowledgeUpdateHandle());
        m_iKnowledgeUpdateHandle = -1;
    }
}

void Axon_Project_Brain::StandStill()
{
    m_uCodeAnimFlags = 0;
    if (m_pxMyServerActor) {
        if (m_pxMyServerActor->m_bIsInMob)
            m_uCodeAnimFlags |= 16;
        else
            m_uCodeAnimFlags |= 2;
    } else {
        m_uCodeAnimFlags |= 2;
    }
    if (m_bUseAnimMovement)
        m_pxMyServerActor->SetLinVelocity(Asura_Maths::ZeroVector3);
}

void Axon_Project_Brain::UpdateKnowledge(const float fTimeslice)
{
    if (IsPaused() || !IsActive())
        return;
    m_pxKnowledgeSystem->Update(fTimeslice);
}

void Axon_Project_Brain::DoMeleeCombo()
{
    Axon_Project_Behaviour_Melee *pxMelee =
        (Axon_Project_Behaviour_Melee *)m_pxFirstBehaviour->GetChildWithType(m_pxFirstBehaviour, 1000, false);
    if (pxMelee) {
        const Simp_ServerActor_NPC *pxNPC = (const Simp_ServerActor_NPC *)m_pxMyServerActor;
        float fMeleeDelay = pxNPC->m_axWeaponData[0].m_fFireDelay;
        pxMelee->m_fMeleeTimer = fMeleeDelay;
        if (m_pxMyClientActor)
            m_pxMyClientActor->m_bComboRequested = true;
    }
}

bool Axon_Project_Brain::IsMoveInProgress() const
{
    Simp_ClientEntity_Actor *pxClientActor = m_pxMyClientActor;
    if (pxClientActor) {
        Simp_Movement_System *pxMovementSystem = pxClientActor->m_pxMovementSystem;
        if (pxMovementSystem)
            return pxMovementSystem->IsMoveInProgress();
    }
    return false;
}

bool Axon_Project_Brain::IsTooFarOutsideGuardZone() const
{
    if (m_uCurrentGuardZone == 999)
        return false;
    if (!m_pxMyServerActor)
        return false;
    Simp_ServerNode_GuardZone *pxGuardZone = Simp_ServerNode_GuardZone::FindEntity(m_uCurrentGuardZone);
    if (!pxGuardZone)
        return false;
    Asura_Vector_3 xPosition = *m_pxMyServerActor->GetPosition();
    float fMaxDistance = m_pxMyServerActor->m_fAllowedDistanceFromGuardZone;
    return pxGuardZone->IsPointTooFarOutsideGuardZone(xPosition, fMaxDistance);
}

void Axon_Project_Brain::CreateTouchKnowledge(const unsigned int uSourceGuid, const unsigned int uClassification,
                                              const float fDamage, const Asura_Vector_3 &xPosition,
                                              const Asura_Vector_3 &xDirection, const unsigned int uDamageType)
{
    if (m_pxKnowledgeSystem)
        m_pxKnowledgeSystem->CreateTouchKnowledge(uSourceGuid, uClassification, fDamage, xPosition, xDirection,
                                                  uDamageType);
}

bool Axon_Project_Brain::CanStrafe() const
{
    Simp_ServerActor_NPC *pxBuddy = FindAttractorParent(Simp_ServerActor_NPC::s_xBuddies, m_uOwnerGuid);
    if (pxBuddy)
        return false;
    return m_bCanStrafe;
}

void Axon_Project_Brain::SetStrafeControl(bool bStrafe, const Asura_Vector_3 &xDirection)
{
    Simp_ServerActor_NPC *pxNPC = (Simp_ServerActor_NPC *)m_pxMyServerActor;
    if (pxNPC) {
        pxNPC->m_bUseStrafeControl = bStrafe;
        if (bStrafe)
            pxNPC->m_fStrafeHeading = Asura_Maths::ArcTangent(xDirection.x, xDirection.z);
    }
}

void Axon_Project_Brain::GetAttackRange(int iAttackType, float &fMinRange, float &fMaxRange) const
{
    if ((unsigned int)iAttackType > 5) {
        fMaxRange = 0.0f;
        fMinRange = 0.0f;
        return;
    }
    const Simp_ServerActor_NPC *pxNPC = (const Simp_ServerActor_NPC *)m_pxMyServerActor;
    float fRange;
    bool bCanMove = m_bCanMove;
    bool bCanFireRanged = bCanMove || m_bCanStationaryFire;
    fMinRange = pxNPC->m_axWeaponData[iAttackType].m_fMinDistance;
    fMaxRange = pxNPC->m_axWeaponData[iAttackType].m_fMaxDistance;
    if (iAttackType > 3 && bCanFireRanged && m_bHasRangedAttack) {
        fRange = pxNPC->m_axWeaponData[3].m_fMaxDistance;
        fMinRange = fMinRange > fRange ? fMinRange : fRange;
        fMaxRange = fMaxRange > fRange ? fMaxRange : fRange;
    }
    if (iAttackType > 2 && bCanMove && m_bHasBerserkAttack) {
        fRange = pxNPC->m_axWeaponData[2].m_fMaxDistance;
        fMinRange = fMinRange > fRange ? fMinRange : fRange;
        fMaxRange = fMaxRange > fRange ? fMaxRange : fRange;
    }
    if (iAttackType > 1 && bCanMove && m_bHasDashAttack) {
        fRange = pxNPC->m_axWeaponData[1].m_fMaxDistance;
        fMinRange = fMinRange > fRange ? fMinRange : fRange;
        fMaxRange = fMaxRange > fRange ? fMaxRange : fRange;
    }
    if (iAttackType > 0 && bCanMove && m_bHasMeleeAttack) {
        fRange = pxNPC->m_axWeaponData[0].m_fMaxDistance;
        fMinRange = fMinRange > fRange ? fMinRange : fRange;
        fMaxRange = fMaxRange > fRange ? fMaxRange : fRange;
    }
}

bool Axon_Project_Brain::IsPerformingDashAttack() const
{
    bool bResult = false;
    if (m_bHasDashAttack) {
        Axon_Behaviour *pxBehaviour = m_pxFirstBehaviour;
        if (pxBehaviour && pxBehaviour->GetType() == 1011 && pxBehaviour->GetChildWithType(pxBehaviour, 1023, true))
            return true;
    }
    return bResult;
}

bool Axon_Project_Brain::IsPerformingBerserkAttack() const
{
    bool bResult = false;
    if (m_bHasBerserkAttack) {
        Axon_Behaviour *pxBehaviour = m_pxFirstBehaviour;
        if (pxBehaviour && pxBehaviour->GetType() == 1011 && pxBehaviour->GetChildWithType(pxBehaviour, 1024, true))
            return true;
    }
    return bResult;
}

bool Axon_Project_Brain::IsFlinching() const
{
    if (!m_pxMyServerActor)
        return false;
    Simp_Movement_System *pxMovementSystem = m_pxMyServerActor->GetMovementSystem();
    if (!pxMovementSystem)
        return false;
    Simp_Move *pxMove = pxMovementSystem->m_pxCurrentMove;
    if (!pxMove)
        return false;
    unsigned int uHash = pxMove->m_uHash;
    if (uHash == 0xc6b8b83e || uHash == 0x4bfd272d || uHash == 0xdf352b2f)    // "Simp_Move_LightFlinch", "Simp_Move_MediumFlinch", "Simp_Move_HeavyFlinch"
        return true;
    return false;
}

bool Axon_Project_Brain::NeedToDodge(Asura_Vector_3 &xDodgeDirection, bool bOnlyHomerball) const
{
    float fRangeSq = 25.0f;
    if (!m_bCanMove)
        return false;
    bool bHomerball = false;
    Asura_Vector_3 xMyPosition = *m_pxMyServerActor->GetPosition();
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Player> xIt(&Simp_ServerEntity_Player::s_xList); !xIt.Done();
         xIt.Next()) {
        const Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
        if (pxPlayer->m_uOwnerGUID == ASURA_GUID_UNREGISTERED || !pxPlayer->m_bIsActive || pxPlayer->IsDead())
            continue;
        Asura_Vector_3 xVelocity = *pxPlayer->GetVelocity();
        if (xVelocity.ApproximatelyEquals(Asura_Maths::ZeroVector3, 1e-6f))
            continue;
        if (pxPlayer->GetClassification() == SIMP_ENTITYCLASS_HOMER) {
            if (((const Simp_ServerEntity_Homer *)pxPlayer)->IsFatBall()) {
                fRangeSq = 100.0f;
                bHomerball = true;
                if (xVelocity.MagnitudeSquared() >= 196.0f)
                    continue;
            }
        }
        if (bOnlyHomerball && !bHomerball)
            continue;
        Asura_Vector_3 xPlayerPosition = *pxPlayer->GetPosition();
        Asura_Vector_3 xToMe = xPlayerPosition - xMyPosition;
        if (xToMe.MagnitudeSquared() > fRangeSq)
            continue;
        Asura_Vector_3 xDirection = xVelocity;
        xDirection.Normalise();
        Asura_Vector_3 xFromPlayer = -xToMe;
        xFromPlayer.Normalise();
        if (xDirection * xFromPlayer < 0.0f)
            continue;
        Asura_Vector_3 xClosest = xPlayerPosition + xDirection * (-xToMe * xDirection);
        if ((xClosest - xMyPosition).MagnitudeSquared() > 2.25f)
            continue;
        xDodgeDirection = xMyPosition - xClosest;
        xDodgeDirection.y = 0.0f;
        xDodgeDirection.Normalise();
        return true;
    }
    return false;
}

void Axon_Project_Brain::Respawn()
{
    if (m_pxKnowledgeSystem)
        m_pxKnowledgeSystem->DestroyAllKnowledge();
    m_uCurrentTargetGuid = ASURA_GUID_UNREGISTERED;
}
