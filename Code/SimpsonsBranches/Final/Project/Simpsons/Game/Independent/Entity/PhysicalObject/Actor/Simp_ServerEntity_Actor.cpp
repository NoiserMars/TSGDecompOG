// Server half of every game character. Brain, chunk and blueprint set-up, physics object, damage, death and
// flinches, messages from the clients and the AI, dialogue, respawn positions, revival and melee bookkeeping.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_ServerEntity_Actor.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_Player_Message.h"
#include "Simp_Msg_Damage.h"
#include "Simp_Moves.h"
#include "Simp_Client.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_Movement_System.h"
#include "Simp_PhysicalObject_Message.h"
#include "Axon_Behaviour.h"
#include "Asura_Timers.h"
#include "Asura_HashedList.h"
#include "Axon_System.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_GameCamera.h"
#include "Simp_CameraMode.h"
#include "Asura_ClientEntity_CameraVolume.h"
#include "Asura_StringUtil.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Sound_Registry.h"
#include "Simp_Damage_System.h"
#include "Simp_Rumble_System.h"
#include "Simp_Message_Actor_BeginMeleeAttack.h"
#include "Simp_Game_Core.h"
#include "Simp_Dialogue_Manager.h"
#include "Simp_Dynamic_Extents.h"
#include "Asura_Dynamic_Extents.h"
#include "Axon_Project_Brain.h"
#include "Asura_Blueprint_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_CommandConsole.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Physics_Object.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Maths.h"
#include "MSL_math.h"
#include "Simp_ServerEntity_DeathVolume.h"
#include "Simp_ServerEntity_DamageVolume.h"
#include "Axon_Project_Route_Manager.h"
#include "Asura_LOS.h"
#include "Simp_LOS.h"
#include "Asura_AI_Navigation.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// The actor list uses its own ctor/dtor.
template <> inline Asura_Hashed_List<Simp_ServerEntity_Actor>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Actor> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Actor>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

float Simp_ServerEntity_Actor::s_fDialogueEnemyDefeatedRange = 5.0f;
float Simp_ServerEntity_Actor::s_fBerserkDamageMultiplier = 2.0f;
static float dbg_fSimp_RechargeWait = 10.0f;
static float dbg_fSimp_RechargeTime = 5.0f;
Asura_Hashed_List<Simp_ServerEntity_Actor> Simp_ServerEntity_Actor::s_xList(4);

// New actor: no brain, no attackers, no stored melee attack. It's a destructible, targetable, inactive neutral
// (allegiance 2) with no respawn position yet, and joins the actor list.
Simp_ServerEntity_Actor::Simp_ServerEntity_Actor(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), m_pxBrain(0), m_uNumAttackers(0),
      m_fStunTimer(0.0f), m_fBlockingTimer(0.0f), m_fPunchRequestedTimer(1e+30f), m_fLastDamageTime(0.0f),
      m_uActorFlags(0), m_iCurrentDialogueNameIndex(-1), m_fRespawnUpdateTimer(0.0f), m_uNumValidRespawnFrames(0),
      m_usRespawnWaypoint(0), m_uChunkedActorFlags(0), m_uUseGuid(ASURA_GUID_UNREGISTERED), m_pxStoredMeleeData(0),
      m_uActorBlueprintHashID(0), m_uAnimTableHashID(0), m_uBehaviourManager(0),
      m_eAllegiance(SIMP_ALLEGIANCE_CIVILIAN), m_eCharacterType(SIMP_CHARACTER_TYPE_GENERIC_ACTOR), m_eBoundingBoxType(SIMP_BB_TYPE_FAT_ADULT),
      m_fAllowedDistanceFromGuardZone(0.0f)
{
    Classification = SIMP_ENTITYCLASS_ACTOR;
    for (int i = 0; i < NUM_SIMP_ALLEGIANCES; i++)
        m_aeAllegianceReaction[i] = SIMP_ALLEGIANCE_REACTION_PEACEFUL;
    m_bIsDestructible = true;
    m_xRespawnPosition.Zero();
    m_fRespawnOri = 0.0f;
    m_xRespawnTestPosition.Zero();
    m_fRespawnTestOri = 0.0f;
    m_bRespawnPositionValid = false;
    m_bIsTargetable = true;
    s_xList.AddToList(this);
}

// Shuts the brain down and deletes it, frees the stored melee attack and leaves the actor list.
Simp_ServerEntity_Actor::~Simp_ServerEntity_Actor()
{
    if (m_pxBrain)
        m_pxBrain->Shutdown();
    delete m_pxBrain;
    free(m_pxStoredMeleeData);
    s_xList.RemoveFromList(this);
}

void Simp_ServerEntity_Actor::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"Dialogue.EnemyDefeatedRange", &s_fDialogueEnemyDefeatedRange, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.BerserkDamageMultiplier", &s_fBerserkDamageMultiplier, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.HealthRechargeDelay", &dbg_fSimp_RechargeWait, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.HealthRechargeTime", &dbg_fSimp_RechargeTime, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
}

// Version 8: physical object, brain, blueprint, chunked flags, behaviour manager and stun timer.
void Simp_ServerEntity_Actor::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 8u;
    Simp_ServerEntity_PhysicalObject::WriteToChunkStream(xStream);
    if (m_pxBrain)
        m_pxBrain->WriteToChunkStream(xStream);
    xStream << m_uActorBlueprintHashID;
    xStream << m_uChunkedActorFlags;
    xStream << m_uBehaviourManager;
    xStream << m_fStunTimer;
}

// Reads the chunk (brain and actor values from version 5, stun timer from version 6) and applies the blueprint.
// Finds the dialogue mapping, decides whether the actor is targetable, starts it, and keeps its position and heading
// as the first respawn position.
void Simp_ServerEntity_Actor::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
    unsigned int uVersion;
    xStream >> uVersion;
    Simp_ServerEntity_PhysicalObject::InitialiseFromChunkBuffer(pcChunkBfr);
    if (uVersion >= 6) {
        if (m_pxBrain)
            m_pxBrain->ReadFromChunkStream(xStream);
        xStream >> m_uActorBlueprintHashID;
        xStream >> m_uChunkedActorFlags;
        xStream >> m_uBehaviourManager;
        xStream >> m_fStunTimer;
    } else if (uVersion == 5) {
        if (m_pxBrain)
            m_pxBrain->ReadFromChunkStream(xStream);
        xStream >> m_uActorBlueprintHashID;
        xStream >> m_uChunkedActorFlags;
        xStream >> m_uBehaviourManager;
    }
    if (m_uActorBlueprintHashID) {
        Asura_Blueprint *pxBlueprint = 0;
        if (Asura_Blueprint_System::GetBlueprint(0x3471fb4b, GetActorBlueprintHashID(), pxBlueprint))    // "Actor Blueprints"
            InitialiseFromBlueprint(*pxBlueprint);
    }
    if (m_iCurrentDialogueNameIndex < 0)
        m_iCurrentDialogueNameIndex = Simp_Dialogue_Manager::GetMappingIndexForChar(m_uSkinID);
    bool bTargetable = true;
    bool bFriend = false;
    if (GetAllegiance() == 3 || GetAllegiance() == 4)
        bFriend = true;
    if (!bFriend && m_aeAllegianceReaction[0] != 2)
        bTargetable = false;
    if (uVersion - 3 <= 4)
        m_bIsTargetable = true;
    if (uVersion >= 3 && !bTargetable)
        m_bIsTargetable = false;
    SetActive(m_bIsActive, false);
    m_bRespawnPositionValid = false;
    m_xRespawnPosition = *GetPosition();
    Asura_Euler_3 xEuler;
    xEuler.FromMatrix(*GetOrientation());
    m_fRespawnOri = xEuler.y;
}

// Applies the blueprint: health, allegiance and the reactions to each allegiance, behaviour manager, character type,
// can-die, bounding-box type, animation table, skin, the blueprint flag, allowed distance from its guard zone, then
// the brain's own values. A player loading a checkpoint keeps the health it had.
void Simp_ServerEntity_Actor::InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint)
{
    float fInitialHealth = m_fInitialHealth;
    float fHealth = m_fHealth;
    Asura_Value xValue;
    if (xBlueprint.GetParameterValue(0xb735025c, xValue)) {    // "health"
        m_fInitialHealth = xValue.GetFloatValue();
        SetHealth(m_fInitialHealth);
        SetHUDHealth(m_fInitialHealth);
    }
    if (xBlueprint.GetParameterValue(0x843f8d15, xValue))    // "Allegiance"
        m_eAllegiance = (SIMP_ALLEGIANCE)xValue.GetIntValue();
    if (xBlueprint.GetParameterValue(0x77f3cc88, xValue))    // "Player Reaction"
        m_aeAllegianceReaction[0] = (SIMP_ALLEGIANCE_REACTION)xValue.GetIntValue();
    if (xBlueprint.GetParameterValue(0xa7de61fe, xValue))    // "Friendly Reaction"
        m_aeAllegianceReaction[1] = (SIMP_ALLEGIANCE_REACTION)xValue.GetIntValue();
    if (xBlueprint.GetParameterValue(0x43d22a26, xValue))
        m_aeAllegianceReaction[2] = (SIMP_ALLEGIANCE_REACTION)xValue.GetIntValue();
    if (xBlueprint.GetParameterValue(0x0fd75c3b, xValue))    // "Enemy One Reaction"
        m_aeAllegianceReaction[3] = (SIMP_ALLEGIANCE_REACTION)xValue.GetIntValue();
    if (xBlueprint.GetParameterValue(0xfd384b15, xValue))    // "Enemy Two Reaction"
        m_aeAllegianceReaction[4] = (SIMP_ALLEGIANCE_REACTION)xValue.GetIntValue();
    if (xBlueprint.GetParameterValue(0x7724374a, xValue))
        m_uBehaviourManager = xValue.GetHashIDValue();
    if (xBlueprint.GetParameterValue(0x11d155d1, xValue))    // "Character Type"
        m_eCharacterType = (SIMP_CHARACTER_TYPE)xValue.GetIntValue();
    if (xBlueprint.GetParameterValue(0x20ad2830, xValue))    // "Can Die"
        m_bCanDie = xValue.GetBoolValue();
    if (xBlueprint.GetParameterValue(0x3bb30a13, xValue))    // "BoundingBox Type"
        SetBBType((SIMP_BB_TYPE)xValue.GetIntValue());
    if (xBlueprint.GetParameterValue(0xa3c980ff, xValue))    // "Anim Table"
        m_uAnimTableHashID = xValue.GetHashIDValue();
    if (xBlueprint.GetParameterValue(0x0035e57d, xValue)) {   // "skin"
        SetSkinAndAnimID(xValue.GetHashIDValue(), 0);
        m_iCurrentDialogueNameIndex = Simp_Dialogue_Manager::GetMappingIndexForChar(m_uSkinID);
    }
    if (xBlueprint.GetParameterValue(0x9ca1609c, xValue))    // "Can Be Knocked Down"
        m_bCanBeKnockedDown = xValue.GetBoolValue();
    if (xBlueprint.GetParameterValue(0x3569b0ea, xValue))    // "AllowedDistanceFromGuardZone"
        m_fAllowedDistanceFromGuardZone = xValue.GetFloatValue();
    if (m_pxBrain)
        m_pxBrain->InitialiseFromBlueprint(xBlueprint);
    if (Simp_Game_Core::IsLoadingCheckpointData() && Simp_ClientEntity_Actor::IsPlayerCharacter(m_eCharacterType)) {
        m_fInitialHealth = fInitialHealth;
        SetHealth(fHealth);
    }
}

bool Simp_ServerEntity_Actor::IsFilledFromChunkBuffer() const
{
    return false;
}

void Simp_ServerEntity_Actor::FillInChunkBuffer(char *&)
{
}

int Simp_ServerEntity_Actor::GetChunkBufferSize()
{
    return 0;
}

void Simp_ServerEntity_Actor::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_Actor *pxActor = new Simp_ServerEntity_Actor(uGUID);
    if (pxActor)
        pxActor->InitialiseFromChunkBuffer(pcChunkBfr);
}

// Switches the physics object to a new type (1..3: actor, dynamic, kinematic), creating it the first time. Keeps
// position and orientation, and velocity too if asked. A main-character actor weighs a third as much.
void Simp_ServerEntity_Actor::SetPhysicsObjectType(int iType, bool bPreserveVelocity)
{
    if ((unsigned int)(iType - 1) <= 2) {
        Asura_Vector_3 xInitialVel = Asura_Maths::ZeroVector3;
        Asura_Vector_3 xInitialPos = Asura_Maths::ZeroVector3;
        Asura_Matrix_3x3 xInitialOri = Asura_Maths::IdentityMatrix3x3;
        if (m_pxDynamicObject) {
            if (bPreserveVelocity) {
                if (m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_ACTOR) {
                    m_pxDynamicObject->GetActorJumpVelocity(xInitialVel);
                } else if (m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_DYNAMIC) {
                    Asura_Vector_3 xTempAngular;
                    m_pxDynamicObject->GetVelocities(xInitialVel, xTempAngular);
                }
            }
            xInitialPos = *m_pxDynamicObject->GetPosition();
            xInitialOri = *m_pxDynamicObject->GetOrientation();
            m_pxDynamicObject->ChangeType((ASURA_PHYSICS_OBJECT_TYPE)iType);
        } else {
            m_pxDynamicObject = Asura_Physics_Object::Create((ASURA_PHYSICS_OBJECT_TYPE)iType);
            m_pxDynamicObject->SetAssociatedEntityGuid(GetGuid());
            m_pxDynamicObject->SetCollisionProxy((Asura_Physics_Object::COLLISION_PROXY)0);
            m_pxDynamicObject->SetFriction(0.0f);
            m_pxDynamicObject->SetGravityScale(3.0f);
            m_pxDynamicObject->SetActorsShouldSlideOffMe(true);
        }
        m_pxDynamicObject->SetPosition(xInitialPos);
        m_pxDynamicObject->SetOrientation(xInitialOri);
        if (bPreserveVelocity && (m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_ACTOR ||
                                  m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_DYNAMIC))
            m_pxDynamicObject->ApplyImpulse(xInitialVel, true);
        if (iType == 1 && m_eCharacterType == 1)
            m_pxDynamicObject->SetInvMass(0.3f);
    }
}

// Sets the bounding-box type and its matching collision box.
void Simp_ServerEntity_Actor::SetBBType(const SIMP_BB_TYPE eType)
{
    m_eBoundingBoxType = eType;
    if (m_pxDynamicObject)
        SetCollisionObject(Simp_Dynamic_Extents::GetCollisionBoxFromBBType(eType));
}

// Gives the physics object the actor bounding box's collision object.
void Simp_ServerEntity_Actor::SetCollisionObject(int iActorBBIndex)
{
    if (m_pxDynamicObject) {
        const Asura_Collision_Object *pxCollObject = Asura_Dynamic_Extents::GetCollisionObject(iActorBBIndex, 0, 999);
        if (pxCollObject)
            m_pxDynamicObject->SetCollisionObject(pxCollObject);
        SetBBIndex(iActorBBIndex);
    }
}

void Simp_ServerEntity_Actor::SetPhysicsObjectAxisConstraint(int iAxisConstraint)
{
    if (m_pxDynamicObject)
        m_pxDynamicObject->SetAxisConstraint((Asura_Physics_Object::AXIS_CONSTRAINT_ID)iAxisConstraint);
}

// Sends the actor's state to its clients and clears the brain's code animation flags.
void Simp_ServerEntity_Actor::MakeClientUpdateMessage()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(0x5b, sizeof(Simp_Message_Actor_ClientUpdate), Classification, 0);
    if (pxMsg) {
        ((Simp_Message_Actor_ClientUpdate *)pxMsg->m_pData)->FillIn_Actor(this);
        if (m_pxBrain)
            m_pxBrain->m_uCodeAnimFlags = 0;
        Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

// Death. A flagged death, or an actor without the blueprint flag, is deactivated straight away. Otherwise it starts
// the death move (the dazed knockout for a non-player in behaviour 5) and plays its death line.
void Simp_ServerEntity_Actor::MakeDeadByMessage(const Simp_Msg_Damage *pxMessage)
{
    Simp_ServerEntity_PhysicalObject::MakeDeadByMessage(pxMessage);
    if (!(pxMessage->m_uFlags & 0x40) && m_bCanBeKnockedDown) {
        Asura_Message *pxFlinchMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Start), 0, 0);
        if (pxFlinchMessage) {
            Simp_Msg_Move_Start *pxData = (Simp_Msg_Move_Start *)pxFlinchMessage->m_pData;
            if (pxData) {
                pxData->m_bFromPlayerSystem = false;
                if (!m_bCanDie && m_pxBrain &&
                    (m_pxBrain->m_pxFirstBehaviour ? m_pxBrain->m_pxFirstBehaviour->GetType() : 0) == 5 &&
                    !Simp_ClientEntity_Actor::IsPlayerCharacter(m_eCharacterType))
                    pxData->m_uID = 0xc6b8b83e;    // "Simp_Move_LightFlinch"
                else
                    pxData->m_uID = 0xdf352b2f;    // "Simp_Move_HeavyFlinch"
                pxData->m_uMsgFlags = 0;
                pxData->m_uStartFlags = 0;
                pxData->m_bForceAbort = true;
                pxData->m_xDirection = pxMessage->m_xDirection;
            }
            pxFlinchMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
            pxFlinchMessage->From = GetGuid();
            pxFlinchMessage->m_bGuaranteed = true;
            Asura_Network::Send(pxFlinchMessage, true, true);
        }
        PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_ATTACKED_KNOCKDOWN);
    } else {
        Asura_Message *pxDeactivateMsg = Asura_Network::CreateMessage(4, 0, 0, 0);
        if (pxDeactivateMsg) {
            HandleMessage(pxDeactivateMsg);
            Asura_Network::DestroyMessage(pxDeactivateMsg);
        }
    }
}

// Takes damage. Invulnerable: none. Dazed: only knockout or finishing hits, and not while its client is in the
// death-volume move. Stun hit only builds the stun timer (max 15).
// First hit by a player character plays the attacked line. Both brains learn of the hit; if the actor survives, the
// chosen flinch move starts. A player's hit makes the other buddies comment.
// Can't die -> knocked out instead (dazed while its client is in a heavy flinch), drops its power orb. Otherwise,
// with no enemy near the attacker, the attacker comments on the kill.
void Simp_ServerEntity_Actor::TakeDamageByMessage(const Simp_Msg_Damage *pxMessage)
{
    if (m_bIsInvulnerable)
        return;
    if (m_bIsDazed && !(pxMessage && ((pxMessage->m_uFlags & 0x10) || (pxMessage->m_uFlags & 0x200))))
        return;
    if (m_bIsDazed && pxMessage && (pxMessage->m_uFlags & 0x200)) {
        if (m_fHealth < 0.01f)
            return;
        Simp_ClientEntity_Actor *pxClient = Simp_ClientEntity_Actor::FindEntity(GetGuid());
        if (pxClient && pxClient->m_pxMovementSystem && pxClient->m_pxMovementSystem->m_pxCurrentMove &&
            pxClient->m_pxMovementSystem->m_pxCurrentMove->m_uHash == 0x540f6026)    // "Simp_Move_DeathVolume"
            return;
    }
    if (pxMessage && pxMessage->m_eType == 3) {
        if (!(m_uResistance & (1 << pxMessage->m_eType))) {
            float fDamage = pxMessage->m_fDamage;
            if (m_bIsActive && !m_bIsDazed)
                m_fStunTimer = Asura_Maths::Min(fDamage + m_fStunTimer, 15.0f);
        }
        return;
    }
    Simp_ServerEntity_Actor *pxAttacker = FindEntity(pxMessage->m_uSourceEntity);
    if (pxAttacker && !m_bReactPCCombatDialoguePlayed &&
        Simp_ClientEntity_Actor::IsPlayerCharacter(pxAttacker->m_eCharacterType)) {
        PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_COMBAT);
        m_bReactPCCombatDialoguePlayed = true;
    }
    if (m_pxBrain && pxAttacker && m_aeAllegianceReaction[pxAttacker->m_eAllegiance])
        m_pxBrain->CreateTouchKnowledge(pxMessage->m_uSourceEntity, pxAttacker->Classification, pxMessage->m_fDamage,
                                        pxMessage->m_xPosition, pxMessage->m_xDirection, pxMessage->m_eType);
    if (pxAttacker && pxAttacker->m_pxBrain) {
        pxAttacker->GetActorBrain()->CreateTouchKnowledge(GetGuid(), GetClassification(), pxMessage->m_fDamage, *GetPosition(),
                                                    -pxMessage->m_xDirection, pxMessage->m_eType);
    }
    float fHealthBefore = m_fHealth;
    Simp_ServerEntity_PhysicalObject::TakeDamageByMessage(pxMessage);
    if (fHealthBefore > m_fHealth)
        m_fLastDamageTime = Asura_Timers::s_fLocalScaledTime;
    if (pxMessage->m_eType == 12) {
        Asura_Message *pxPFXMessage = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_PFX, sizeof(Simp_MsgData_PlayPFX), Classification, 0);
        if (pxPFXMessage) {
            Simp_MsgData_PlayPFX *pxData = (Simp_MsgData_PlayPFX *)pxPFXMessage->m_pData;
            pxData->m_uPFXEffectHash = 0xbcfbb39a;    // "Mob_Electrocuted_E"
            pxData->m_uMarkerHash = 0;
            pxData->m_bAttach = true;
            pxPFXMessage->From = GetGuid();
            Send(pxPFXMessage, GetGuid());
        }
    }
    if (m_fHealth > 0.0f && pxMessage) {
        unsigned int uFlinchID = ChooseDamageFlinchMove(pxMessage);
        if (uFlinchID) {
            Asura_Message *pxFlinchMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Start), 0, 0);
            if (pxFlinchMessage) {
                Simp_Msg_Move_Start *pxData = (Simp_Msg_Move_Start *)pxFlinchMessage->m_pData;
                if (pxData) {
                    pxData->m_uID = uFlinchID;
                    pxData->m_uMsgFlags = 0;
                    pxData->m_uStartFlags = 0;
                    pxData->m_bForceAbort = true;
                    pxData->m_xDirection = pxMessage->m_xDirection;
                }
                pxFlinchMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
                pxFlinchMessage->From = GetGuid();
                pxFlinchMessage->m_bGuaranteed = true;
                Asura_Network::Send(pxFlinchMessage, true, true);
            }
        }
        return;
    }
    if (pxAttacker && pxAttacker->GetCharacterType() >= 1 && pxAttacker->GetCharacterType() <= 4) {
        for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies); !xIt.Done(); xIt.Next()) {
            const Simp_ServerActor_NPC *pxBuddy = (const Simp_ServerActor_NPC *)xIt.GetCurrent();
            if (pxBuddy->m_eCharacterType != pxAttacker->m_eCharacterType && pxBuddy->m_bIsActive && !pxBuddy->m_bIsDazed)
                pxBuddy->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_FROM_BUDDYPC_POSITIVE);
        }
    }
    if (!m_bCanDie) {
        if (m_pxBrain && (m_pxBrain->m_pxFirstBehaviour ? m_pxBrain->m_pxFirstBehaviour->GetType() : 0) == 5 &&
            !Simp_ClientEntity_Actor::IsPlayerCharacter(m_eCharacterType)) {
            SetHealth(10.0f);
            m_bIsDazed = false;
        } else {
            Simp_ClientEntity_Actor *pxClient = Simp_ClientEntity_Actor::FindEntity(GetGuid());
            bool bHeavyFlinch;
            if (pxClient && pxClient->IsInHeavyFlinchOrDazedMove())
                bHeavyFlinch = true;
            else
                bHeavyFlinch = false;
            if (bHeavyFlinch) {
                SetHealth(0.0001f);
                m_bIsDazed = true;
            } else {
                SetHealth(0.01f);
                m_bIsDazed = false;
            }
            if (m_eCharacterType == 1)
                PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_ATTACKED_KNOCKDOWN_HOMER);
            else if (m_eCharacterType == 2)
                PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_ATTACKED_KNOCKDOWN_BART);
            else
                PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_ATTACKED_KNOCKDOWN);
            DropPowerOrb();
        }
        SetHUDHealth(m_fHealth);
        return;
    }
    if (pxAttacker) {
        bool bNoEnemyNear = true;
        for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xNotBuddies); !xIt.Done();
             xIt.Next()) {
            const Simp_ServerActor_NPC *pxNPC = xIt.GetCurrent();
            if (pxNPC && (*pxAttacker->GetPosition() - *pxNPC->GetPosition()).MagnitudeSquared() < 25.0f &&
                GetGuid() != pxNPC->GetGuid() && pxNPC->m_aeAllegianceReaction[0] == 2 && pxNPC->m_bIsActive)
                bNoEnemyNear = false;
        }
        if (bNoEnemyNear) {
            if (m_uActorBlueprintHashID == 0x79e9e9f2 || m_uActorBlueprintHashID == 0xcba42209)    // "MOB_Police_Melee", "MOB_Police_Ranged"
                pxAttacker->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_ENEMY_DEFEATED_COP);
            else if (m_uActorBlueprintHashID == 0xa1df9cdc || m_uActorBlueprintHashID == 0xbfcecae8)    // "MOB_ItchyKid", "MOB_ScratchyKid"
                pxAttacker->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_ENEMY_DEFEATED_KID);
            else
                pxAttacker->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_ENEMY_DEFEATED);
        }
    }
}

inline void Simp_ServerEntity_Actor::DropPowerOrb() const
{
}

// Teleports the actor. Its brain drops what it was doing and tells the move system. The new position and heading
// become the respawn position (not confirmed safe yet).
void Simp_ServerEntity_Actor::TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation,
                                         bool bInformClients)
{
    Asura_ServerEntity_PhysicalObject::TeleportTo(xPosition, xOrientation, bInformClients);
    if (m_pxBrain) {
        m_pxBrain->ResetBehaviourState();
        Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_MOVE, sizeof(Simp_Msg_Move), 0, 0);
        if (pxMsg) {
            Simp_Msg_Move *pxData = (Simp_Msg_Move *)pxMsg->m_pData;
            if (pxData)
                pxData->m_bFromPlayerSystem = false;
            pxMsg->To = m_pxBrain->m_uOwnerGuid;
            pxMsg->From = m_pxBrain->m_uOwnerGuid;
            Asura_Network::Send(pxMsg, true, true);
        }
    }
    m_bRespawnPositionValid = false;
    m_xRespawnPosition = xPosition;
    Asura_Euler_3 xEuler;
    xEuler.FromMatrix(xOrientation);
    m_fRespawnOri = xEuler.y;
}

// Melee attack waiting to hit: the entities it has hit so far, and the attack's values.
class Stored_Melee_Data {
public:
    unsigned int m_auEntitiesHit[16];   // 0x00
    int m_iNumEntitiesHit;              // 0x40
    float m_fDamage;                    // 0x44
    float m_fRange;                     // 0x48
    float m_fMinRange;                  // 0x4C
    float m_fHeight;                    // 0x50
    float m_fHalfAngleWidth;            // 0x54
    unsigned int m_uDamageFlags;        // 0x58
    SIMP_DAMAGETYPE m_eDamageType;      // 0x5C
};
typedef char StoredMeleeDataSize[sizeof(Stored_Melee_Data) == 96 ? 1 : -1];

// Sound message: who made the sound, where, how far it carries, and what kind.
struct Simp_Msg_RegisterSound {
    unsigned int m_uSourceGuid;
    unsigned int m_uClassification;
    Asura_Vector_3 m_xPosition;
    float m_fRange;
    unsigned int m_uSoundType;
};

// Daze message: whether the actor is dazed, and whether its stun ends.
struct Simp_Msg_Dazed {
    unsigned int m_bDazed:1, m_bEndStun:1;
};

// Activation, death respawns, AI messages for the brain, allegiance / targetability / invulnerability changes, melee
// attacks (immediate, or stored to hit over the next frames), sounds, dazes. Anything else goes to the physical
// object.
bool Simp_ServerEntity_Actor::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID()) {
    case ASURA_MSG_ACTIVATE:
        if (IsDead())
            return true;
        if (!m_bIsActive)
            SendMessagesForEvent(0);
        SetActive(true, true);
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), false);
        return true;
    case ASURA_MSG_DEACTIVATE:
        if (m_bIsActive)
            SendMessagesForEvent(1);
        SetActive(false, true);
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), false);
        return true;
    case SIMP_MSGID_MOVE_START:
    case SIMP_MSGID_MOVE:
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), true);
        return true;
    case SIMP_MSGID_REVIVE:
        if (IsDead()) {
            Respawn(*GetPosition(), *GetOrientation());
            return true;
        }
        break;
    case ASURA_MSG_AXON_GAMESCENE_ANIM_SEQUENCE:
        if (pxMessage->m_pData) {
            m_xAnimSequenceData = *(const Axon_Gamescene_AnimSequenceData *)pxMessage->m_pData;
            Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), false);
        }
        return true;
    case SIMP_MSGID_USABLE_SIMPSON_NEEDED:
        if (pxMessage->m_pData)
            Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), true);
        return true;
    case SIMP_MSGID_START_DDR_MODE:
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), true);
        return true;
    case SIMP_MSGID_SWITCH_ALLEGIANCE: {
        const Simp_Msg_SwitchAllegiance *pxData = (const Simp_Msg_SwitchAllegiance *)pxMessage->m_pData;
        if (pxData) {
            m_eAllegiance = (SIMP_ALLEGIANCE)pxData->m_uNewAllegiance;
            for (int i = 0; i < NUM_SIMP_ALLEGIANCES; i++)
                m_aeAllegianceReaction[i] = (SIMP_ALLEGIANCE_REACTION)pxData->m_auAllegianceReaction[i];
        }
        return true;
    }
    case SIMP_MSGID_SET_INVULNERABLE:
        if (pxMessage->m_pData)
            m_bIsInvulnerable = *(const bool *)pxMessage->m_pData;
        return true;
    case ASURA_MSG_AXON_SET_PAUSED:
    case ASURA_MSG_AXON_GAMESCENE_LEAVE_GAMESCENE_AI:
    case ASURA_MSG_AXON_GAMESCENE_NEVER_STOP_AT_NODE:
    case ASURA_MSG_AXON_GAMESCENE_LEAVE_NODE_IF_THERE:
    case ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_CANCEL:
    case ASURA_MSG_AXON_GAMESCENE_FORCE_ACTOR_EXIT:
    case ASURA_MSG_AXON_GAMESCENE_ALWAYS_STOP_AT_NODE:
    case SIMP_MSGID_SET_GUARD_ZONE:
    case SIMP_MSGID_SET_MOVEABLE:
    case SIMP_MSGID_CREATE_BEHAVIOUR_WITHGUID:
    case SIMP_MSGID_SET_IGNORE_ATTRACTORS:
    case SIMP_MSGID_SET_FOLLOW_MOVEMENT_ENABLED:
    case SIMP_MSGID_FOLLOW_ACTOR:
        if (m_pxBrain)
            m_pxBrain->DoHandleMessage(pxMessage);
        return true;
    case SIMP_MSGID_ALERT_TO_PLAYERS:
    case SIMP_MSGID_SET_LOOK_AT:
    case SIMP_MSGID_CUTSCENE:
    case SIMP_MSGID_REFRESH_ROUTE:
    case SIMP_MSGID_INFORM_ALLIES_ABOUT_TARGET:
        if (m_pxBrain && m_pxBrain->m_bActive)
            m_pxBrain->DoHandleMessage(pxMessage);
        return true;

    case ASURA_MSG_AXON_GAMESCENE_PATHFIND_TO_NODE:
    case ASURA_MSG_AXON_GAMESCENE_TELEPORT_TO_NODE:
    case ASURA_MSG_AXON_GAMESCENE_ATTRACTOR_NODE_PULSE:
    case ASURA_MSG_AXON_GAMESCENE_ATTRACT_TO_NODE:
        if (m_pxBrain && m_pxBrain->m_bActive && m_pxBrain->m_bCanMove)
            m_pxBrain->DoHandleMessage(pxMessage);
        return true;
    case SIMP_MSGID_PLAY_DIALOGUE_EVENT:
        if (m_bIsActive)
            Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), false);
        return true;
    case SIMP_MSGID_DAZED: {
        const Simp_Msg_Dazed *pxData = (const Simp_Msg_Dazed *)pxMessage->m_pData;
        if (pxData) {
            m_bIsDazed = pxData->m_bDazed;
            if (pxData->m_bEndStun)
                m_fStunTimer = 0.0f;
        }
        return true;
    }
    case SIMP_MSGID_BEGIN_MELEE_ATTACK: {
        const Simp_Message_Actor_BeginMeleeAttack *pxData =
            (const Simp_Message_Actor_BeginMeleeAttack *)pxMessage->m_pData;
        if (pxData) {
            float fDamage = pxData->m_fDamage;
            if (fDamage == Simp_Message_Actor_BeginMeleeAttack::fMELEE_DAMAGE_USE_WEAPON_DATA)
                fDamage = GetMeleeDamage();
            if (pxData->m_bEndImmediately) {
                int iNumHits = 0;
                const Asura_Matrix_3x3 &xOri = *GetOrientation();
                float fAngle = atan2f(xOri.e13, xOri.e33);
                Asura_Vector_3 xPosition = *GetPosition();
                xPosition.y -= 0.5f * pxData->m_fHeight;
                if (pxData->m_fMinRange > 0.0f) {
                    xPosition -= Asura_Vector_3(xOri.e13, xOri.e23, xOri.e33) *
                                 pxData->m_fMinRange;
                }
                unsigned int auEntitiesHit[16];
                auEntitiesHit[0] = 999;
                auEntitiesHit[1] = 999;
                auEntitiesHit[2] = 999;
                auEntitiesHit[3] = 999;
                auEntitiesHit[4] = 999;
                auEntitiesHit[5] = 999;
                auEntitiesHit[6] = 999;
                auEntitiesHit[7] = 999;
                auEntitiesHit[8] = 999;
                auEntitiesHit[9] = 999;
                auEntitiesHit[10] = 999;
                auEntitiesHit[11] = 999;
                auEntitiesHit[12] = 999;
                auEntitiesHit[13] = 999;
                auEntitiesHit[14] = 999;
                auEntitiesHit[15] = 999;
                if (IsBerserk())
                    fDamage *= s_fBerserkDamageMultiplier;
                if (m_pxBrain && m_pxBrain->m_uCurrentTargetGuid != ASURA_GUID_UNREGISTERED) {
                    if (Simp_Damage_System::FanSingleTarget(m_pxBrain->m_uCurrentTargetGuid, GetGuid(), xPosition,
                                                            pxData->m_fRange, pxData->m_fHeight, fAngle,
                                                            pxData->m_fHalfAngleWidth, fDamage, pxData->m_eDamageType,
                                                            pxData->m_uDamageFlags | 0x80, true, true,
                                                            pxData->m_fMinRange)) {
                        iNumHits = 1;
                        auEntitiesHit[0] = m_pxBrain->m_uCurrentTargetGuid;
                    }
                } else {
                    Simp_Damage_System::Fan(GetGuid(), xPosition, pxData->m_fRange, pxData->m_fHeight, fAngle,
                                            pxData->m_fHalfAngleWidth, fDamage, pxData->m_eDamageType,
                                            pxData->m_uDamageFlags | 0x80, true, &iNumHits, auEntitiesHit, 16,
                                            true, pxData->m_fMinRange);
                }
                if (iNumHits > 0) {
                    PlayImpactSoundEvent(auEntitiesHit, iNumHits);
                    Simp_Rumble_System::PlayAnyRumble((SimpRumbleEffect)pxData->m_eRumbleEffect, GetGuid(), xPosition);
                    if (m_pxBrain && Simp_ClientEntity_Actor::IsPlayerCharacter(m_eCharacterType))
                        m_pxBrain->DoMeleeCombo();
                }
            } else {
                if (m_pxStoredMeleeData)
                    free(m_pxStoredMeleeData);
                m_pxStoredMeleeData = (Stored_Melee_Data *)malloc(sizeof(Stored_Melee_Data));
                if (m_pxStoredMeleeData) {
                    m_pxStoredMeleeData->m_auEntitiesHit[0] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[1] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[2] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[3] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[4] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[5] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[6] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[7] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[8] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[9] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[10] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[11] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[12] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[13] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[14] = 999;
                    m_pxStoredMeleeData->m_auEntitiesHit[15] = 999;
                    m_pxStoredMeleeData->m_iNumEntitiesHit = 0;
                    m_pxStoredMeleeData->m_fDamage = fDamage;
                    m_pxStoredMeleeData->m_fRange = pxData->m_fRange;
                    m_pxStoredMeleeData->m_fMinRange = pxData->m_fMinRange;
                    m_pxStoredMeleeData->m_fHeight = pxData->m_fHeight;
                    m_pxStoredMeleeData->m_fHalfAngleWidth = pxData->m_fHalfAngleWidth;
                    m_pxStoredMeleeData->m_uDamageFlags = pxData->m_uDamageFlags;
                    m_pxStoredMeleeData->m_eDamageType = pxData->m_eDamageType;
                    UpdateStoredMeleeAttack();
                }
                Simp_Rumble_System::PlayAnyRumble((SimpRumbleEffect)pxData->m_eRumbleEffect, GetGuid(), *GetPosition());
            }
            UsePower(pxData->m_fPowerCost);
        }
        return true;
    }
    case SIMP_MSGID_END_MELEE_ATTACK:
        if (m_pxStoredMeleeData) {
            free(m_pxStoredMeleeData);
            m_pxStoredMeleeData = 0;
        }
        return true;
    case SIMP_MSGID_REGISTER_SOUND: {
        const Simp_Msg_RegisterSound *pxData = (const Simp_Msg_RegisterSound *)pxMessage->m_pData;
        Axon_Sound_Registry *pxSoundRegistry = Axon_System::s_pxSoundRegistry;
        if (pxData && pxSoundRegistry)
            pxSoundRegistry->RegisterSound(pxData->m_uSourceGuid, pxData->m_uClassification, pxData->m_xPosition,
                                           pxData->m_fRange, pxData->m_uSoundType);
        return true;
    }
    case SIMP_MSGID_IMPULSE:
        if (m_pxBrain && !m_pxBrain->m_bCanMove)
            return true;
        break;
    case SIMP_MSGID_PLAY_PFX:
    case SIMP_MSGID_PLAY_PFX_WITH_ID:
        if (!m_bIsActive)
            return true;
        return Simp_ServerEntity_PhysicalObject::HandleMessage(pxMessage);
    case SIMP_MSGID_SET_TARGETABLE:
        m_bIsTargetable = *(const bool *)pxMessage->m_pData;
        return true;
    }
    return Simp_ServerEntity_PhysicalObject::HandleMessage(pxMessage);
}

// Counts down the stun and punch-request timers, keeps blocking until the blocking time runs out, and recharges a
// player character's health a while after it was last hurt. Then the stored melee attack and the respawn position.
void Simp_ServerEntity_Actor::Update()
{
    Simp_ServerEntity_PhysicalObject::Update();
    if (m_fStunTimer > 0.0f)
        m_fStunTimer -= Asura_Timers::s_fGameTime;
    if (m_fPunchRequestedTimer <= 0.6f)
        m_fPunchRequestedTimer += Asura_Timers::s_fGameTime;
    if (m_bIsBlocking) {
        m_fBlockingTimer += Asura_Timers::GetGameTimeSlice();
        if (m_fBlockingTimer > Axon_Project_Tactical_System::s_fBlockingTime) {
            m_pxBrain->m_uCodeAnimFlags &= ~0x400;
            m_bIsBlocking = false;
        } else {
            m_pxBrain->m_uCodeAnimFlags |= 0x400;
        }
    }
    if (Simp_ClientEntity_Actor::IsPlayerCharacter(m_eCharacterType) && !Simp_Game_Core::s_bRequestDeathFail &&
        Asura_Timers::s_fLocalScaledTime - m_fLastDamageTime > dbg_fSimp_RechargeWait && m_fHealth < m_fInitialHealth) {
        float fHealthToFull = m_fInitialHealth - m_fHealth;
        SetHealth(m_fHealth +
                  Asura_Maths::Min(Asura_Timers::s_fGameTime / dbg_fSimp_RechargeTime * m_fInitialHealth, fHealthToFull));
    }
    UpdateStoredMeleeAttack();
    UpdateRespawnLocation();
}

// Plays the announcer's line for an action. In the last level's finale (11_NEVQc) three of the lines are skipped
// while an active player's default camera is up.
void Simp_ServerEntity_Actor::PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAMES eActionName) const
{
    if ((eActionName == 30 || eActionName == 31 || eActionName == 28) &&
        Asura_StringUtil::StartsWith(Simp_Dialogue_Manager::GetCurrentLevelFilename(), "11_NEVQc", true)) {
        for (Asura_Hashed_List_ConstIt<Simp_ClientEntity_Player> xIt(&Simp_ClientEntity_Player::s_xList); !xIt.Done();
             xIt.Next()) {
            Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)(xIt.GetCurrent());
            if (pxPlayer->IsActive()) {
                Simp_GameCamera *pxGameCamera = pxPlayer->m_pxGameCamera;
                if (pxGameCamera->IsDefaultCameraActive() == true)
                    return;
                if (pxGameCamera->IsStaticCameraActive() || pxGameCamera->IsFixedCameraActive()) {
                    Simp_CameraMode *pxMode = pxGameCamera->GetCameraMode();
                    if (pxMode && Asura_ClientEntity_CameraVolume::FindEntity(pxMode->GetCameraVolumeGuid()))
                        Asura_Euler_3 xLookOrient = pxGameCamera->GetCameraLookOrient();
                }
            }
        }
    }
    unsigned int uHash = Simp_Dialogue_Manager::FindDialogueEventHashForAnnouncerAction(
        Simp_Dialogue_Manager::GetActionString(eActionName));
    if (uHash) {
        Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_DIALOGUE_EVENT, sizeof(Simp_MsgData_PlayDialogueEvent), 0, 0);
        if (pxMsg) {
            Simp_MsgData_PlayDialogueEvent *pxData = (Simp_MsgData_PlayDialogueEvent *)pxMsg->m_pData;
            pxData->m_uDialogueEventHash = uHash;
            pxData->m_bInterrupt = false;
            pxData->m_uFlags = 0;
            Send(pxMsg, ASURA_GUID_CLIENT);
        }
    }
}

// Plays the actor's dialogue for an action while it's active (interrupting for its death line).
void Simp_ServerEntity_Actor::PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAMES eActionName) const
{
    if (m_bIsActive) {
        const char *szEACharName = Simp_Dialogue_Manager::GetDialogueEACharacterName(m_iCurrentDialogueNameIndex);
        if (szEACharName && m_bIsActive) {
            unsigned int uHash = Simp_Dialogue_Manager::FindDialogueEventHashForCharacterAction(
                szEACharName, Simp_Dialogue_Manager::GetActionString(eActionName));
            if (uHash) {
                Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_DIALOGUE_EVENT, sizeof(Simp_MsgData_PlayDialogueEvent), 0, 0);
                if (pxMsg) {
                    Simp_MsgData_PlayDialogueEvent *pxData = (Simp_MsgData_PlayDialogueEvent *)pxMsg->m_pData;
                    pxData->m_uDialogueEventHash = uHash;
                    pxData->m_bInterrupt = eActionName == 3;
                    pxData->m_uFlags = 0;
                    Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
                }
            }
        }
    }
}

float Simp_ServerEntity_Actor::GetMeleeDamage() const
{
    return Simp_Damage_System::s_fPunchDamage;
}

// After a load the brain finishes its set-up (a mob member joins its mob).
void Simp_ServerEntity_Actor::PostLoadInitialise()
{
    if (m_pxBrain) {
        if (!m_bIsInMob)
            m_pxBrain->PostLoadInitialise();
        else
            m_pxBrain->InitialiseMobMember(999);
    }
}

// Activates or deactivates the actor. Inactive: hidden from line-of-sight tests, never updates, physics object
// ignored, brain told. Active: updates its clients again and its brain restarts.
void Simp_ServerEntity_Actor::SetActive(bool bActive, bool bInformClients)
{
    m_bIsActive = bActive;
    if (m_bIsActive) {
        if (m_pxBrain) {
            Asura_Message *pxMsg = Asura_Network::CreateMessage(3, 0, 0, 0);
            if (pxMsg)
                m_pxBrain->DoHandleMessage(pxMsg);
            Asura_Network::DestroyMessage(pxMsg);
            m_pxBrain->m_uCodeAnimFlags |= 2;
        }
        SetPhysicalObjectFlags(m_uPhysicalObjectFlags & ~0x40);
        SetAlwaysUpdateClient(true);
        SetNeverUpdates(false);
        if (bInformClients)
            MakeClientUpdateMessage();
        if (m_pxBrain)
            m_pxBrain->m_uCodeAnimFlags |= 2;
        if (m_pxDynamicObject && m_pxDynamicObject->IsIgnore())
            m_pxDynamicObject->SetIgnore(false);
    } else {
        SetPhysicalObjectFlags(m_uPhysicalObjectFlags | 0x40);
        if (bInformClients)
            MakeClientUpdateMessage();
        SetNeverUpdateClient();
        SetNeverUpdates(true);
        if (m_pxDynamicObject && !m_pxDynamicObject->IsIgnore())
            m_pxDynamicObject->SetIgnore(true);
        if (m_pxBrain) {
            Asura_Message *pxMsg = Asura_Network::CreateMessage(4, 0, 0, 0);
            if (pxMsg)
                m_pxBrain->DoHandleMessage(pxMsg);
            Asura_Network::DestroyMessage(pxMsg);
        }
    }
}

bool Simp_ServerEntity_Actor::IsMoveInProgress() const
{
    Simp_Movement_System *pxMovementSystem = GetMovementSystem();
    if (pxMovementSystem)
        return pxMovementSystem->IsMoveInProgress();
    return false;
}

// Client actor's movement system, if there is one.
Simp_Movement_System *Simp_ServerEntity_Actor::GetMovementSystem() const
{
    Simp_ClientEntity_Actor *pxClient = Simp_ClientEntity_Actor::FindEntity(GetGuid());
    if (pxClient) {
        Simp_Movement_System *pxMovementSystem = pxClient->m_pxMovementSystem;
        if (pxMovementSystem)
            return pxMovementSystem;
    }
    return 0;
}

bool Simp_ServerEntity_Actor::IsFlinching() const
{
    Simp_ClientEntity_Actor *pxClient = Simp_ClientEntity_Actor::FindEntity(GetGuid());
    if (pxClient && pxClient->m_bIsFlinching)
        return true;
    return false;
}

bool Simp_ServerEntity_Actor::IsHostileTowards(SIMP_ALLEGIANCE eAllegiance) const
{
    return m_aeAllegianceReaction[eAllegiance] == 2;
}

// Puts the actor back at full health at the given place: no longer dazed, stunned or blocking, brain restarted with
// no gamescene sequence. It's activated, its move system and respawn listeners are told, and an actor that can die
// collides with dynamic objects again.
void Simp_ServerEntity_Actor::Respawn(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation)
{
    SetHealth(GetInitialHealth());
    SetHUDHealth(GetInitialHealth());
    TeleportTo(xPosition, xOrientation, true);
    m_bIsDazed = false;
    SetIsBlocking(false);
    m_fStunTimer = 0.0f;
    if (m_pxBrain) {
        m_pxBrain->Respawn();
        Axon_Gamescene_AnimSequenceData xAnimSequenceData;
        xAnimSequenceData.m_uAnimTemplateSequenceID = 0xffffffff;
        m_xAnimSequenceData = xAnimSequenceData;
    }
    Asura_Message *pxActivateMsg = Asura_Network::CreateMessage(3, 0, 0, 0);
    if (pxActivateMsg)
        Send(pxActivateMsg, GetGuid());
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE, sizeof(Simp_Msg_Move), 0, 0);
    if (pxMessage) {
        Simp_Msg_Move *pxData = (Simp_Msg_Move *)pxMessage->m_pData;
        if (pxData)
            pxData->m_bFromPlayerSystem = false;
        Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
    Asura_Message *pxRespawnMessage = Asura_Network::CreateMessage(SIMP_MSGID_RESPAWN, 0, 0, 0);
    if (pxRespawnMessage)
        Send(pxRespawnMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
    if (m_bCanDie) {
        Asura_Physics_Object *pxPhysicsObject = GetPhysicsObject();
        if (pxPhysicsObject)
            pxPhysicsObject->SetIgnoreDynamicObjects(false);
    }
}

// Starts or stops blocking. The brain's block animation flag follows.
void Simp_ServerEntity_Actor::SetIsBlocking(const bool bIsBlocking)
{
    if (bIsBlocking) {
        m_pxBrain->m_uCodeAnimFlags |= 0x400;
        m_fBlockingTimer = 0.0f;
        m_bIsBlocking = true;
    } else {
        m_pxBrain->m_uCodeAnimFlags &= ~0x400;
        m_bIsBlocking = false;
    }
}

void Simp_ServerEntity_Actor::RequestPunch(const bool bPunch)
{
    m_bPunchRequested = bPunch;
    if (bPunch)
        m_fPunchRequestedTimer = 0.0f;
}

// True if a punch was requested recently or the brain is in a melee attack.
bool Simp_ServerEntity_Actor::IsMeleeAttacking() const
{
    bool bReturnValue = m_fPunchRequestedTimer <= 0.6f;
    if (!bReturnValue && m_pxBrain && m_pxBrain->m_bMeleeAttacking)
        return true;
    return bReturnValue;
}

const Asura_Vector_3 &Simp_ServerEntity_Actor::GetRespawnPosition() const
{
    return m_xRespawnPosition;
}

float Simp_ServerEntity_Actor::GetRespawnOri() const
{
    return m_fRespawnOri;
}

void Simp_ServerEntity_Actor::SetRespawnPosition(const Asura_Vector_3 &xPosition)
{
    m_xRespawnPosition = xPosition;
}

void Simp_ServerEntity_Actor::SetRespawnOri(float fOri)
{
    m_fRespawnOri = fOri;
}

// Keeps the respawn position current. After the update delay it takes a place where the actor can be stored for a few
// frames running (pos and heading read on the third frame, from the client player's own physics object if any),
// confirmed after the fifth. Then the delay restarts.
void Simp_ServerEntity_Actor::UpdateRespawnLocation()
{
    if (m_fRespawnUpdateTimer > 0.0f) {
        m_fRespawnUpdateTimer -= Asura_Timers::s_fGameTime;
        m_uNumValidRespawnFrames = 0;
    } else if (CanStoreRespawnLocation(m_uNumValidRespawnFrames == 3)) {
        m_uNumValidRespawnFrames++;
        if (m_uNumValidRespawnFrames == 3) {
            const Asura_Physics_Object *pxPhysicsObject;
            const Simp_ClientEntity_Player *pxPlayer = Simp_ClientEntity_Player::FindEntity(GetGuid());
            if (pxPlayer)
                pxPhysicsObject = pxPlayer->GetPhysicsObject();
            else
                pxPhysicsObject = GetPhysicsObject();
            if (pxPhysicsObject) {
                m_xRespawnTestPosition = *pxPhysicsObject->GetPosition();
                m_fRespawnTestOri = pxPhysicsObject->GetOrientation()->Heading();
            } else {
                m_xRespawnTestPosition = *GetPosition();
                m_fRespawnTestOri = GetOrientation()->Heading();
            }
        } else if (m_uNumValidRespawnFrames >= 5) {
            m_uNumValidRespawnFrames = 0;
            m_xRespawnPosition = m_xRespawnTestPosition;
            m_fRespawnOri = m_fRespawnTestOri;
            m_bRespawnPositionValid = true;
            m_fRespawnUpdateTimer = 0.5f;
        }
    } else {
        m_uNumValidRespawnFrames = 0;
    }
}

// Respawn position can be stored while the actor is on the floor (not dazed, not on a rest frame, outside all death
// and damage volumes) and can't die. The LOS test also wants open space just above it and a waypoint the route
// manager accepts.
bool Simp_ServerEntity_Actor::CanStoreRespawnLocation(bool bDoLOSTest)
{
    if (m_bIsDazed)
        return false;
    const Asura_Physics_Object *pxPhysicsObject;
    const Simp_ClientEntity_Player *pxPlayer = Simp_ClientEntity_Player::FindEntity(GetGuid());
    if (pxPlayer)
        pxPhysicsObject = pxPlayer->GetPhysicsObject();
    else
        pxPhysicsObject = GetPhysicsObject();
    if (!pxPhysicsObject->IsInContactWithFloor())
        return false;
    if (pxPhysicsObject->HasRestFrame())
        return false;
    if (Simp_ServerEntity_DeathVolume::IsPositionInAnyDeathVolume(GetVTPosition()))
        return false;
    if (Simp_ServerEntity_DamageVolume::IsPositionInAnyDamageVolume(GetVTPosition()))
        return false;
    if (m_bCanDie)
        return false;
    if (bDoLOSTest) {
        Asura_Vector_3 xLOSPosition = *pxPhysicsObject->GetPosition();
        xLOSPosition.y -= 0.25f;
        Asura_Vector_3 xLOSDirection(0.0f, 1.0f, 0.0f);
        Asura_LOS_InputData xLOSInput;
        xLOSInput.Initialise(xLOSPosition, xLOSDirection, GetGuid(), 1.0f);
        Asura_LOS_OutputData *pxLOSOutput = Asura_LOS::TestAgainstEnvironment(&xLOSInput);
        if (!pxLOSOutput->m_bHitEnvironment)
            return false;
        if (!Axon_Project_Route_Manager::CanStoreRespawnLocation(*GetPosition(), m_usRespawnWaypoint))
            return false;
    }
    return true;
}

// True if a death volume of the given type kills the actor. The dolphins and the ice sumo survive the first kind;
// only the fire sumo survives the third.
bool Simp_ServerEntity_Actor::IsVulnerableTo(SIMP_DEATHVOLUMETYPE eType)
{
    switch (eType) {
    case 0:
        if (m_uSkinID == 0x6be58a8f || m_uSkinID == 0x721367ab || m_uSkinID == 0x250ae4ed || m_uSkinID == 0x97a96f50 ||    // "dolphin_grunt", "dolphin_shooter", "dolphin_snorky", "sumo_ice"; "Sumo_Ice"
            m_uSkinID == 0x5d8aefe3)    // "Sumo_Wind"
            return false;
        return true;
    case 2:
        return m_uSkinID != 0x5d833611;    // "sumo_fire"; "Sumo_Fire"
    case 1:
    case 3:
        return true;
    default:
        return true;
    }
}

// 0 for a light hit, 1 for a medium one, 2 for a heavy one.
int Simp_ServerEntity_Actor::GetDamageLevel(float fDamage) const
{
    if (fDamage >= 71.0f)
        return 2;
    if (fDamage >= 21.0f)
        return 1;
    return 0;
}

// Flinch move for a hit. Light flinch in a gamescene. Heavy flinch (with the character's line) for a heavy or flagged
// hit if the blueprint allows one. Otherwise a medium or light flinch by damage level.
unsigned int Simp_ServerEntity_Actor::ChooseDamageFlinchMove(const Simp_Msg_Damage *pxMessage)
{
    if (m_pxBrain && (m_pxBrain->m_pxFirstBehaviour ? m_pxBrain->m_pxFirstBehaviour->GetType() : 0) == 5)
        return 0xc6b8b83e;    // "Simp_Move_LightFlinch"
    int iDamageLevel = GetDamageLevel(pxMessage->m_fDamage);
    if (iDamageLevel == 2 || (pxMessage->m_uFlags & 0x100)) {
        if (!m_bCanBeKnockedDown)
            return 0;
        if (m_eCharacterType == 1)
            PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_ATTACKED_KNOCKDOWN_HOMER);
        else if (m_eCharacterType == 2)
            PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_ATTACKED_KNOCKDOWN_BART);
        else
            PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_ATTACKED_KNOCKDOWN);
        return 0xdf352b2f;    // "Simp_Move_HeavyFlinch"
    }
    if (iDamageLevel == 1)
        return 0x4bfd272d;    // "Simp_Move_MediumFlinch"
    if (iDamageLevel == 0)
        return 0xc6b8b83e;    // "Simp_Move_LightFlinch"
    return 0;
}

// A knocked-out actor (dazed, almost no health) can be revived by another actor that's allowed to revive, standing
// close by at about the same height and facing it, with nothing in between.
bool Simp_ServerEntity_Actor::CanBeRevived(const Simp_ServerEntity_Actor *pxSaviour) const
{
    if (!pxSaviour)
        return false;
    if (pxSaviour->GetGuid() == GetGuid())
        return false;
    if (!m_bIsActive)
        return false;
    if (IsDead())
        return false;
    if (!m_bIsDazed)
        return false;
    if (m_fHealth > 0.01f)
        return false;
    if (!pxSaviour->CanRevive())
        return false;
    Asura_Vector_3 xSaviourPosition = *pxSaviour->GetPosition();
    Asura_Vector_3 xOffset = *GetPosition() - xSaviourPosition;
    if (Asura_Maths::Abs(xOffset.y) > 1.0f)
        return false;
    Asura_Vector_3 xFlatOffset(xOffset.x, 0.0f, xOffset.z);
    if (xFlatOffset.MagnitudeSquared() > 4.0f)
        return false;
    const Asura_Matrix_3x3 &xSaviourOri = *pxSaviour->GetOrientation();
    Asura_Vector_3 xSaviourFacing(xSaviourOri.e13, xSaviourOri.e23, xSaviourOri.e33);
    xFlatOffset.Normalise();
    if (xFlatOffset * xSaviourFacing < 0.0f)
        return false;
    if (xOffset.MagnitudeSquared() > 0.01f) {
        float fDist = xOffset.Normalise();
        xSaviourPosition.y += -0.5f;
        Asura_LOS_InputData xInput;
        xInput.Initialise(xSaviourPosition, xOffset, 999, fDist);
        Asura_LOS_OutputData *pxOutput = Simp_LOS::TestAgainstEnvironmentAndStatics(&xInput);
        if (pxOutput->m_fDistanceToIntersection < fDist)
            return false;
    }
    return true;
}

// Starts the saviour's revive-buddy move, used on this actor.
void Simp_ServerEntity_Actor::Revive(const Simp_ServerEntity_Actor *pxSaviour)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Usable_Start), 0, 0);
    if (pxMessage) {
        Simp_Msg_Move_Usable_Start *pxData = (Simp_Msg_Move_Usable_Start *)pxMessage->m_pData;
        if (pxData) {
            pxData->m_uID = 0xf262d429;    // "Simp_Move_ReviveBuddy"
            pxData->m_uUsableGuid = GetGuid();
            pxData->m_bDontMove = false;
            pxData->m_bFromPlayerSystem = false;
            pxData->m_bForceAbort = true;
            pxMessage->To = pxSaviour->GetGuid();
            pxMessage->From = GetGuid();
            pxMessage->m_bGuaranteed = true;
            Asura_Network::Send(pxMessage, true, true);
        }
    }
}

// Hits with the stored melee attack. The fan in front of the actor (from half its height down, pulled back by the
// minimum range) adds to the entities hit so far, and the newly hit ones play the impact sound.
#pragma auto_inline off
void Simp_ServerEntity_Actor::UpdateStoredMeleeAttack()
{
    if (m_pxStoredMeleeData) {
        const Asura_Matrix_3x3 &xOrientation = *GetOrientation();
        float fHeading = atan2f(xOrientation.e13, xOrientation.e33);
        int iNumEntitiesHit = m_pxStoredMeleeData->m_iNumEntitiesHit;
        Asura_Vector_3 xLocation = *GetPosition();
        xLocation.y -= 0.5f * m_pxStoredMeleeData->m_fHeight;
        if (m_pxStoredMeleeData->m_fMinRange > 0.0f)
            xLocation -= Asura_Vector_3(xOrientation.e13, xOrientation.e23, xOrientation.e33) *
                         m_pxStoredMeleeData->m_fMinRange;
        float fDamage = m_pxStoredMeleeData->m_fDamage;
        if (IsBerserk())
            fDamage *= s_fBerserkDamageMultiplier;
        Simp_Damage_System::Fan(GetGuid(), xLocation, m_pxStoredMeleeData->m_fRange, m_pxStoredMeleeData->m_fHeight,
                                fHeading, m_pxStoredMeleeData->m_fHalfAngleWidth, m_pxStoredMeleeData->m_fDamage,
                                m_pxStoredMeleeData->m_eDamageType, m_pxStoredMeleeData->m_uDamageFlags | 0x80, true,
                                &m_pxStoredMeleeData->m_iNumEntitiesHit, m_pxStoredMeleeData->m_auEntitiesHit, 16, true,
                                m_pxStoredMeleeData->m_fMinRange);
        if (m_pxStoredMeleeData->m_iNumEntitiesHit > iNumEntitiesHit)
            PlayImpactSoundEvent(&m_pxStoredMeleeData->m_auEntitiesHit[iNumEntitiesHit], 16 - iNumEntitiesHit);
    }
}
#pragma auto_inline reset

// Impact sound for the actor's weapon (its blueprint's weapon skin). Hit-a-body sound if one of the entities hit is
// an actor, else the hard-surface one. Bare fists and unknown weapons punch.
void Simp_ServerEntity_Actor::PlayImpactSoundEvent(unsigned int *puTarget, int iCount)
{
    bool bHitActor = false;
    for (int i = 0; i < iCount; i++) {
        if (puTarget[i] == 999)
            break;
        if (FindEntity(puTarget[i])) {
            bHitActor = true;
            break;
        }
    }
    Asura_Blueprint *pxBlueprint = 0;
    int iWeaponSkin = 0;
    if (Asura_Blueprint_System::GetBlueprint(0x3471fb4b, m_uActorBlueprintHashID, pxBlueprint)) {    // "Actor Blueprints"
        Asura_Value xValue;
        if (pxBlueprint->GetParameterValue(0xe53c0501, xValue))    // "Weapon Skin"
            iWeaponSkin = xValue.GetIntValue();
    }
    switch (iWeaponSkin) {
    case 0x0696d3fc:    // "torch"
        PlaySoundEventOnClients(bHitActor ? 0xf6eec3fd : 0x397de9a1);    // "imp_torch_torso", "imp_torch_hard"
        break;
    case 0x3de5261c:    // "crowbar"
        PlaySoundEventOnClients(bHitActor ? 0xfed5edf7 : 0xef6f24ea);    // "imp_tireiron_torso", "imp_tireiron_mtls"
        break;
    case 0xec3f81b6:    // "baton02"
    case 0x4a51a7ed:    // "museum_guard_baton"
        PlaySoundEventOnClients(0x67525eb5);    // "imp_baton_torso"
        break;
    case 0x002ea4b6:    // "club"
        PlaySoundEventOnClients(bHitActor ? 0x385d237d : 0xe9038857);    // "imp_club_torso", "imp_club_conc"
        break;
    case 0x5ecf07d1:    // "bare_fist"
        PlaySoundEventOnClients(0x0ad6ec98);    // "code_punch_person"
        break;
    case 0x889d1ddb:    // "brokenbottle"
        PlaySoundEventOnClients(bHitActor ? 0x728a4171 : 0x5e82edad);    // "imp_broken_bottle_torso", "imp_broken_bottle_hard"
        break;
    case 0x6ebf492e:    // "cattleprod"
        PlaySoundEventOnClients(0x763f43b5);    // "imp_cattleprod_torso"
        break;
    case 0xd51e8e88:    // "kidsbat"
        PlaySoundEventOnClients(bHitActor ? 0xa53ad496 : 0x0d97e7aa);    // "imp_bat_torso", "imp_bat_wood"
        break;
    case 0xe3a99d9f:    // "plunger"
        PlaySoundEventOnClients(bHitActor ? 0xb905b820 : 0x1678f195);    // "imp_plunger_torso", "imp_plunger_mtlg"
        break;
    case 0x0661321f:    // "purse"
        PlaySoundEventOnClients(0x2b37f653);    // "imp_purse_head"
        break;
    case 0x5ab9e8a1:    // "wood2x4"
        PlaySoundEventOnClients(0xf4123c2f);    // "imp_2x4_torso"
        break;
    case 0xca2b18a3:    // "shovel"
        PlaySoundEventOnClients(bHitActor ? 0x45abe8ea : 0x23447f97);    // "imp_shovel_torso", "imp_shovel_mtls"
        break;
    case 0x20783002:    // "pitchfork"
        PlaySoundEventOnClients(bHitActor ? 0x3085b503 : 0x5c644c5e);
        break;
    case 0x066f2705:    // "quill"
        PlaySoundEventOnClients(0xd83718d2);    // "imp_quill"
        break;
    default:
        PlaySoundEventOnClients(0x0ad6ec98);    // "code_punch_person"
        break;
    }
}

// True if the actor is outside every waypoint and more than 2.5 beyond the nearest one's radius, or 2 below it.
bool Simp_ServerEntity_Actor::IsTooFarOutsideWaypoints() const
{
    Asura_Vector_3 xActorPos = *GetPosition();
    unsigned short usNearestWaypoint =
        Asura_AI_Navigation_System::s_xHandler.FindWaypointNearestTo(xActorPos, 251, false, true, true);
    Asura_AI_NavVertex *pxNearestWaypoint = Asura_AI_Navigation_System::s_xHandler.GetWaypoint(usNearestWaypoint);
    if (!pxNearestWaypoint)
        return true;
    if (!Asura_AI_Navigation_System::s_xHandler.IsPositionInWaypoint(xActorPos, usNearestWaypoint)) {
        Asura_Vector_3 xDiff = xActorPos - pxNearestWaypoint->m_xPosition;
        float fDistToWaypoint = xDiff.Magnitude() - pxNearestWaypoint->m_fRadius;
        if (fDistToWaypoint > 2.5f)
            return true;
        if (pxNearestWaypoint->m_xPosition.y - xActorPos.y > 2.0f)
            return true;
    }
    return false;
}

// Counts the NPCs whose brains target this actor (plus the attacker, if it isn't one of them). The attacker is turned
// down when there are more than a grunt group allows and it's the furthest away of them.
bool Simp_ServerEntity_Actor::TooManyAttackersRejection(const Simp_ServerEntity_Actor *pxAttacker) const
{
    m_uNumAttackers = 0;
    unsigned int uFurthestGuid = ASURA_GUID_UNREGISTERED;
    bool bAttackerCounted = false;
    float fFurthestDistanceSquared = 0.0f;
    unsigned int uGuid = GetGuid();
    Asura_Vector_3 xPosition = *GetPosition();
    for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xList); !xIt.Done(); xIt.Next()) {
        Simp_ServerActor_NPC *pxNPC = xIt.GetCurrent();
        if (pxNPC && pxNPC->m_pxBrain && uGuid == pxNPC->m_pxBrain->m_uCurrentTargetGuid) {
            float fDistanceSquared = (*pxNPC->GetPosition() - xPosition).MagnitudeSquared();
            if (fDistanceSquared > fFurthestDistanceSquared) {
                fFurthestDistanceSquared = fDistanceSquared;
                uFurthestGuid = pxNPC->GetGuid();
            }
            if (pxAttacker->GetGuid() == pxNPC->GetGuid())
                bAttackerCounted = true;
            m_uNumAttackers++;
        }
    }
    if (!bAttackerCounted) {
        if ((*pxAttacker->GetPosition() - xPosition).MagnitudeSquared() > fFurthestDistanceSquared)
            uFurthestGuid = pxAttacker->GetGuid();
        m_uNumAttackers++;
    }
    if ((int)m_uNumAttackers > Axon_Project_Tactical_System::s_iGruntMaxAttackers && uFurthestGuid == pxAttacker->GetGuid())
        return true;
    return false;
}
