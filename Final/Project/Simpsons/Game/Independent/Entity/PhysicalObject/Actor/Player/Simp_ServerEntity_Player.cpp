// Shared server player: creation from chunks and start points, ownership changes between humans and AI buddies,
// client commands (orientation, pos, use, revive, switch, punch, berserk), damage and death, immunity, power,
// switching between player characters.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerEntity_Bart.h"
#include "Simp_ServerEntity_Homer.h"
#include "Simp_ServerEntity_Lisa.h"
#include "Simp_ServerEntity_Marge.h"
#include "Simp_ServerEntity_StartPoint.h"
#include "Simp_ServerEntity_UsableObject.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_ClientEntity_UsableObject.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_Player_Metrics.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_Player_HUD.h"
#include "Simp_Platform_HUD_IDs.h"
#include "Simp_Player_Message.h"
#include "Simp_PhysicalObject_Message.h"
#include "Simp_Moves.h"
#include "Simp_Msg_Damage.h"
#include "Simp_Game_Core.h"
#include "Simp_Settings.h"
#include "Simp_Score_System.h"
#include "Simp_Rumble_System.h"
#include "Simp_Dialogue_Manager.h"
#include "Axon_Brain.h"
#include "Axon_Project_Messages.h"
#include "Asura_Blueprint_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_String.h"
#include "Asura_StringUtil.h"
#include "Asura_CommandConsole.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Physics_Object.h"
#include "Asura_Render.h"
#include "Asura_Timers.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Maths.h"
#include "MSL_math.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"
#include "Simp_GUIDs.h"

// The player list uses its own ctor/dtor.
template <> inline Asura_Hashed_List<Simp_ServerEntity_Player>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Player> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Player>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

float Simp_ServerEntity_Player::s_fDialogueLowHealthWarning = 30.0f;
float Simp_ServerEntity_Player::s_fImmuneDuration = 30.0f;
bool Simp_ServerEntity_Player::s_bImmuneToDamage;
float Simp_ServerEntity_Player::s_fImmunityEffectDisplayThreshold = 1.0f;
float Simp_ServerEntity_Player::s_fImmunityRunningOutThreshold = 5.0f;
bool Simp_ServerEntity_Player::s_bFullPower;
float Simp_ServerEntity_Player::s_fBerserkMinPowerPercentage = 50.0f;
float Simp_ServerEntity_Player::s_fBerserkPowerCountdownRate = 5.0f;
int Simp_ServerEntity_Player::s_ePlayerSwitchState;
unsigned int Simp_ServerEntity_Player::s_uSwitchFromGuid = 999;
unsigned int Simp_ServerEntity_Player::s_uSwitchToGuid = 999;
unsigned int Simp_ServerEntity_Player::s_uPlayer0LastCharacterType;
unsigned int Simp_ServerEntity_Player::s_uPlayer1LastCharacterType;
Asura_Hashed_List<Simp_ServerEntity_Player> Simp_ServerEntity_Player::s_xList;

// Ends any player switch. Both screens fade back in at once.
inline void Simp_ServerEntity_Player::CancelPlayerSwitch()
{
    if (s_ePlayerSwitchState) {
        for (unsigned int u = 0; u < 2; u++)
            Simp_Game_Core::FadeIn(u, 0.0f);
        s_ePlayerSwitchState = 0;
        s_uSwitchFromGuid = 999;
        s_uSwitchToGuid = 999;
    }
}

// True in the two hot-seat Wii moments.
inline bool IsHotSeatGame()
{
    return Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_BARTWINGS ||
           Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING;
}

Simp_ServerEntity_Player::Simp_ServerEntity_Player(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerEntity_Actor(999),
      m_fImmunityTimer(0.0f), m_uUsableSimpsonNeeded(0),
      m_pxMetrics(&Simp_ClientEntity_Player::s_xDefaultPlayerMetrics), m_uServerEntityPlayerFlags(0), m_fPower(0.0f)
{
    Classification = SIMP_ENTITYCLASS_PLAYER;
    m_pxDynamicObject = 0;
    SetPhysicsObjectType(3, false);
    m_pxDynamicObject->SetIgnore(true);
    s_xList.AddToList(this);
    m_uOwnerGUID = ASURA_GUID_UNREGISTERED;
    m_uRespawnGuid = ASURA_GUID_UNREGISTERED;
    SetHUDHealth(m_fHealth);
    m_eAllegiance = SIMP_ALLEGIANCE_PLAYER;
    m_bDialogueLowHealthEnabled = true;
    if (Asura_StringUtil::StartsWith(Simp_Dialogue_Manager::GetCurrentLevelFilename(), "11_NEVQ", true) &&
        !Asura_StringUtil::StartsWith(Simp_Dialogue_Manager::GetCurrentLevelFilename(), "11_NEVQc", true))
        m_bDialogueLowHealthEnabled = false;
}

// Leaves the player list and ends any player switch.
Simp_ServerEntity_Player::~Simp_ServerEntity_Player()
{
    s_xList.RemoveFromList(this);
    CancelPlayerSwitch();
}

void Simp_ServerEntity_Player::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 2u;
    Simp_ServerEntity_Actor::WriteToChunkStream(xStream);
    xStream << m_uOwnerGUID;
    xStream << m_uRespawnGuid;
    xStream << m_fPower;
}

bool Simp_ServerEntity_Player::IsChunkBufferServerOnly() const
{
    return true;
}

void Simp_ServerEntity_Player::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    pcChunkBfr += 4;
    Simp_ServerEntity_Actor::InitialiseFromChunkBuffer(pcChunkBfr);
    m_uOwnerGUID = *(const unsigned int *)pcChunkBfr;
    pcChunkBfr += 4;
    m_uRespawnGuid = *(const unsigned int *)pcChunkBfr;
    pcChunkBfr += 4;
    m_fPower = *(const float *)pcChunkBfr;
    pcChunkBfr += 4;
}

void Simp_ServerEntity_Player::InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint)
{
    Simp_ServerEntity_Actor::InitialiseFromBlueprint(xBlueprint);
}

bool Simp_ServerEntity_Player::IsFilledFromChunkBuffer() const
{
    return false;
}

void Simp_ServerEntity_Player::FillInChunkBuffer(char *&)
{
}

int Simp_ServerEntity_Player::GetChunkBufferSize()
{
    return 0;
}

// New player of the chunk's Simpson.
void Simp_ServerEntity_Player::CreateFromChunkBuffer(unsigned int uGuid, unsigned short usClassification,
                                                     const char *&pcChunkBfr)
{
    Simp_ServerEntity_Player *pxPlayer = 0;
    switch (usClassification) {
    case SIMP_ENTITYCLASS_BART:
        pxPlayer = new Simp_ServerEntity_Bart(uGuid);
        break;
    case SIMP_ENTITYCLASS_HOMER:
        pxPlayer = new Simp_ServerEntity_Homer(uGuid);
        break;
    case SIMP_ENTITYCLASS_LISA:
        pxPlayer = new Simp_ServerEntity_Lisa(uGuid);
        break;
    case SIMP_ENTITYCLASS_MARGE:
        pxPlayer = new Simp_ServerEntity_Marge(uGuid);
        break;
    }
    if (pxPlayer) {
        pxPlayer->InitialiseFromChunkBuffer(pcChunkBfr);
        if (Simp_Game_Core::IsLoadingCheckpointData())
            pxPlayer->MakeClientUpdateMessage();
    }
}

// New player at a start point: the start point's Simpson, with its blueprint, full health, position and heading.
void Simp_ServerEntity_Player::CreateAtStartPoint(const Simp_ServerEntity_StartPoint *pxStartPoint)
{
    Simp_ServerEntity_Player *pxPlayer = 0;
    unsigned int uNewGUID = pxStartPoint->m_usPlayerIndex + 2000;
    switch (pxStartPoint->m_usCharacterClassification) {
    case SIMP_ENTITYCLASS_BART:
        pxPlayer = new Simp_ServerEntity_Bart(uNewGUID);
        break;
    case SIMP_ENTITYCLASS_HOMER:
        pxPlayer = new Simp_ServerEntity_Homer(uNewGUID);
        break;
    case SIMP_ENTITYCLASS_LISA:
        pxPlayer = new Simp_ServerEntity_Lisa(uNewGUID);
        break;
    case SIMP_ENTITYCLASS_MARGE:
        pxPlayer = new Simp_ServerEntity_Marge(uNewGUID);
        break;
    }
    if (pxPlayer) {
        pxPlayer->m_uActorBlueprintHashID = pxStartPoint->m_uPlayerBlueprintHashID;
        Asura_Blueprint *pxBlueprint;
        if (Asura_Blueprint_System::GetBlueprint(0x3471fb4b, pxPlayer->m_uActorBlueprintHashID, pxBlueprint))    // "Actor Blueprints"
            pxPlayer->InitialiseFromBlueprint(*pxBlueprint);
        pxPlayer->SetIsTargetable(false);
        pxPlayer->m_fInitialHealth = pxPlayer->GetMaxHealthPoints();
        pxPlayer->SetHealth(pxPlayer->m_fInitialHealth);
        pxPlayer->InitialisePosition(pxStartPoint->GetPosition());
        pxPlayer->SetOrientation(pxStartPoint->GetOrientation());
        pxPlayer->MakeClientUpdateMessage();
        Asura_Message *pxMsg = Asura_Network::CreateMessage(4, 0, 0, 0);
        if (pxMsg) {
            pxPlayer->HandleMessage(pxMsg);
            Asura_Network::DestroyMessage(pxMsg);
        }
        pxPlayer->m_bRespawnPositionValid = false;
        pxPlayer->SetRespawnPosition(pxStartPoint->GetPosition());
        Asura_Euler_3 xEuler;
        xEuler.FromMatrix(pxStartPoint->GetOrientation());
        pxPlayer->SetRespawnOri(xEuler.y);
    }
}

// - 3 / 4: becomes an AI buddy / a human player again (which also ends berserk mode). The client hears it too.
// - 0x8042: new owner. A human taking over from a buddy takes the buddy's health, respawn point and daze. The
//   player tells itself to become human or AI, and remembers each local player's last Simpson.
// - 0x8050 / 0x805b: passed on to the client.
// - 0x8051: the client's command.
bool Simp_ServerEntity_Player::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage)
        return false;
    switch (pxMessage->GetMsgID()) {
    case SIMP_MSGID_IMPULSE:
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
        return true;
    case ASURA_MSG_ACTIVATE:
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
        break;
    case ASURA_MSG_DEACTIVATE:
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
        m_bBerserkModeActive = false;
        break;
    case SIMP_MSGID_PLAYER_COMMAND:
        HandlePlayerCommandMessage((const Simp_ClientEntity_Player_CommandMessage *)pxMessage->GetData());
        return true;
    case SIMP_MSGID_DETACH_CAMERA:
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
        return true;
    case SIMP_MSGID_PLAYER_OWNERSHIP: {
        const Simp_Msg_PlayerOwnership *pxData = (const Simp_Msg_PlayerOwnership *)pxMessage->GetData();
        m_uOwnerGUID = pxData->m_uOwnerGUID;
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
        unsigned short usMsgID = 3;
        if (pxData->m_uOwnerGUID == ASURA_GUID_UNREGISTERED)
            usMsgID = 4;
        if (usMsgID == 3 && pxData->m_bMatchToBuddy)
            SyncFromBuddy();
        Asura_Message *pxMsg = Asura_Network::CreateMessage(usMsgID, 0, 0, 0);
        if (pxMsg)
            Send(pxMsg, Guid);
        if ((unsigned int)Simp_Settings::s_eGameType - SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD > 3) {
            if (m_uOwnerGUID != ASURA_GUID_UNREGISTERED) {
                if (m_uOwnerGUID == 1000)
                    s_uPlayer0LastCharacterType = Classification;
                else
                    s_uPlayer1LastCharacterType = Classification;
            }
        }
        return true;
    }
    }
    return Simp_ServerEntity_Actor::HandleMessage(pxMessage);
}

// Takes over the state of the buddy playing this player's Simpson: health, respawn point and daze.
void Simp_ServerEntity_Player::SyncFromBuddy()
{
    Simp_ServerActor_NPC *pxBuddyPtr, *pxOtherBuddy;
    FindBuddyPointers(this, &pxBuddyPtr, &pxOtherBuddy);
    if (pxBuddyPtr) {
        SetHealth(pxBuddyPtr->m_fHealth);
        SetHUDHealth(m_fHealth);
        m_fLastDamageTime = pxBuddyPtr->m_fLastDamageTime;
        SetRespawnPosition(pxBuddyPtr->GetRespawnPosition());
        SetRespawnOri(pxBuddyPtr->GetRespawnOri());
        m_bRespawnPositionValid = pxBuddyPtr->m_bRespawnPositionValid;
    }
    if (m_fHealth < 0.01f)
        m_bIsDazed = true;
    else
        m_bIsDazed = false;
}

// New upgrades. The player (or, while it's an AI buddy, the buddy playing its Simpson) takes the health level's
// maximum, keeping the same fraction of it.
void Simp_ServerEntity_Player::RefreshFromUpgrades()
{
    if (IsActive()) {
        float fOldInitHealth = GetInitialHealth();
        m_fInitialHealth = GetMaxHealthPoints();
        SetHealth(GetHealth() * GetInitialHealth() / fOldInitHealth);
        SetHUDHealth(m_fHealth);
    } else {
        m_fInitialHealth = GetMaxHealthPoints();
        Simp_ServerActor_NPC *pxBuddyPtr, *pxOtherBuddy;
        FindBuddyPointers(this, &pxBuddyPtr, &pxOtherBuddy);
        if (pxBuddyPtr) {
            float fOldInitHealth = pxBuddyPtr->GetInitialHealth();
            pxBuddyPtr->m_fInitialHealth = GetMaxHealthPoints();
            pxBuddyPtr->SetHealth(pxBuddyPtr->GetHealth() * pxBuddyPtr->GetInitialHealth() / fOldInitHealth);
            SetHUDHealth(m_fHealth);
        }
    }
}

// Gives the player to a human (999 = AI). Buddies swap places with the players: the buddy of the previous player's
// Simpson takes its place; if they match, this player takes its own buddy's place. Previous player -> AI, this one ->
// human. A player dropping out sends its buddy away.
bool Simp_ServerEntity_Player::SetUnderHumanControl(unsigned int uNewOwnerGUID,
                                                    const Simp_ServerEntity_Player *pxPreviousPlayerActor,
                                                    bool bMatchToBuddy)
{
    Simp_ServerActor_NPC *pxNewBuddyPtr, *pxOldBuddyPtr;
    bool bIsDroppingOut;
    if (uNewOwnerGUID == ASURA_GUID_UNREGISTERED) {
        pxPreviousPlayerActor = this;
        FindBuddyPointers(this, &pxOldBuddyPtr, &pxNewBuddyPtr);
        pxNewBuddyPtr = 0;
        bIsDroppingOut = true;
    } else {
        FindBuddyPointers(this, &pxNewBuddyPtr, &pxOldBuddyPtr);
        bIsDroppingOut = false;
    }
    if (pxOldBuddyPtr && pxPreviousPlayerActor)
        pxOldBuddyPtr->TeleportTo(*pxPreviousPlayerActor->GetPosition(), *pxPreviousPlayerActor->GetOrientation(), true);
    if (pxNewBuddyPtr && bMatchToBuddy)
        TeleportTo(*pxNewBuddyPtr->GetPosition(), *pxNewBuddyPtr->GetOrientation(), true);
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_PLAYER_OWNERSHIP, sizeof(Simp_Msg_PlayerOwnership), 0, 0);
    if (pxMessage) {
        pxMessage->From = Guid;
        Simp_Msg_PlayerOwnership *pxData = (Simp_Msg_PlayerOwnership *)pxMessage->GetData();
        if (pxPreviousPlayerActor && !bIsDroppingOut) {
            pxMessage->To = pxPreviousPlayerActor->Guid;
            pxData->m_uOwnerGUID = ASURA_GUID_UNREGISTERED;
            pxData->m_bMatchToBuddy = bMatchToBuddy;
            Asura_Network::Send(pxMessage, false, true);
        }
        pxMessage->To = Guid;
        pxData->m_uOwnerGUID = uNewOwnerGUID;
        pxData->m_bMatchToBuddy = bMatchToBuddy;
        Asura_Network::Send(pxMessage, true, true);
    }
    if (pxNewBuddyPtr) {
        Asura_Message *pxBuddyMessage = Asura_Network::CreateMessage(4, 0, 0, 0);
        if (pxBuddyMessage)
            Send(pxBuddyMessage, pxNewBuddyPtr->Guid);
    }
    if (pxOldBuddyPtr && pxPreviousPlayerActor && pxPreviousPlayerActor->m_uOwnerGUID == ASURA_GUID_UNREGISTERED) {
        Asura_Message *pxBuddyMessage = Asura_Network::CreateMessage(3, 0, 0, 0);
        if (pxBuddyMessage)
            Send(pxBuddyMessage, pxOldBuddyPtr->Guid);
        if (!bIsDroppingOut) {
            Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SWITCHTO_CHARACTER);
            switch (Classification) {
            case SIMP_ENTITYCLASS_BART:
                Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SWITCHTO_BART);
                break;
            case SIMP_ENTITYCLASS_HOMER:
                Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SWITCHTO_HOMER);
                break;
            case SIMP_ENTITYCLASS_LISA:
                Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SWITCHTO_LISA);
                break;
            case SIMP_ENTITYCLASS_MARGE:
                Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_SWITCHTO_MARGE);
                break;
            }
        }
    }
    if (Classification == SIMP_ENTITYCLASS_MARGE && !bIsDroppingOut)
        SetMobToFollowActor(Guid);
    else if (pxOldBuddyPtr && pxPreviousPlayerActor && pxPreviousPlayerActor->Classification == SIMP_ENTITYCLASS_MARGE)
        SetMobToFollowActor(pxOldBuddyPtr->Guid);
    return true;
}

// Client command. Player takes the client's heading and pos. Use target gets used (use anim on the client player),
// else revived. Switch request starts a switch to the other player if the other player's buddy can switch. Punch and
// berserk requests passed on.
void Simp_ServerEntity_Player::HandlePlayerCommandMessage(const Simp_ClientEntity_Player_CommandMessage *pxMessage)
{
    Asura_Euler_3 xEuler(0.0f, pxMessage->m_fOrientY, 0.0f);
    Asura_Matrix_3x3 xActorOrient;
    xEuler.ToMatrix(xActorOrient);
    SetOrientation(xActorOrient);
    SetPosition(pxMessage->m_xPosition);
    if (pxMessage->m_uUseTargetGuid != ASURA_GUID_UNREGISTERED) {
        if (s_ePlayerSwitchState == 1)
            CancelPlayerSwitch();
        if (!m_bIsDazed) {
            Simp_ServerEntity_UsableObject *pxUsable =
                FindAttractorParent(Simp_ServerEntity_UsableObject::s_xList, pxMessage->m_uUseTargetGuid);
            if (pxUsable && pxUsable->CanUse(this, 0)) {
                Simp_ClientEntity_UsableObject *pxClientUsable =
                    FindAttractorParent(Simp_ClientEntity_UsableObject::s_xList, pxMessage->m_uUseTargetGuid);
                Simp_ClientEntity_Player *pxClientPlayer = FindAttractorParent(Simp_ClientEntity_Player::s_xList, Guid);
                if (pxClientUsable && pxClientPlayer) {
                    unsigned int uAnimID = pxClientUsable->GetUseAnimID(pxClientPlayer);
                    if (uAnimID)
                        pxClientPlayer->PlayAnim(uAnimID, 0, 0.2f, false, 1, true, false, -1.0f, true, -1.0f, -1.0f,
                                                 -1.0f, false);
                }
                pxUsable->Use(this);
                Simp_Rumble_System::PlayRumble(SIMP_RUMBLE_EFFECT_USE, Guid);
            } else {
                Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxMessage->m_uUseTargetGuid);
                if (pxActor && pxActor->CanBeRevived(this))
                    pxActor->Revive(this);
            }
        }
    }
    if (pxMessage->m_bPlayerSwitch && !s_ePlayerSwitchState && !Simp_Game_Core::s_bRequestDeathFail) {
        Simp_ServerEntity_Player *pxOtherPlayer = FindEntity(Guid == 2000 ? 2001 : 2000);
        if (pxOtherPlayer && pxOtherPlayer->m_uOwnerGUID == ASURA_GUID_UNREGISTERED) {
            Simp_ServerActor_NPC *pxOtherBuddyPtr, *pxOtherBuddy;
            FindBuddyPointers(this, &pxOtherBuddyPtr, &pxOtherBuddy);
            bool bCanBeSetUnderHumanControl = pxOtherBuddy ? pxOtherBuddy->CanSwitch() : true;
            if (bCanBeSetUnderHumanControl)
                BeginPlayerSwitch(this, pxOtherPlayer);
        }
    }
    if (pxMessage->m_bPunchRequested)
        RequestPunch(pxMessage->m_bPunchRequested);
    if (pxMessage->m_bBerserkRequested)
        RequestBerserk();
}

// Damage, unless the client player is in one of Homer's forms or the player is dazed or immune (an unblockable hit still
// lands). A player going down ends the game if the other player (or the other Simpson's buddy) is down too.
void Simp_ServerEntity_Player::TakeDamageByMessage(const Simp_Msg_Damage *pxMessage)
{
    const Simp_ClientEntity_Player *pxClientPlayer = Simp_ClientEntity_Player::FindEntity(Guid);
    if ((!pxClientPlayer || !pxClientPlayer->m_pxMovementSystem || !pxClientPlayer->m_pxMovementSystem->m_pxCurrentMove ||
         pxClientPlayer->m_pxMovementSystem->m_pxCurrentMove->m_uHash != 0x916b6b1f) &&    // "Simp_Move_Use"
        !m_bIsDazed && ((pxMessage->m_uFlags & 0x10) || !IsImmune())) {
        Simp_ServerEntity_Actor::TakeDamageByMessage(pxMessage);
        if (m_fHealth < 0.01f) {
            if (Simp_Settings::s_uNumberOfLocalPlayers == 2) {
                unsigned int uOtherGuid = 2000;
                if (Guid == 2000)
                    uOtherGuid = 2001;
                const Simp_ClientEntity_Player *pxOtherPlayer = Simp_ClientEntity_Player::FindEntity(uOtherGuid);
                if (pxOtherPlayer->m_fHealth < 0.01f)
                    Simp_Game_Core::RequestDeathFail();
            } else {
                for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies); !xIt.Done();
                     xIt.Next()) {
                    Simp_ServerActor_NPC *pxBuddy = xIt.GetCurrent();
                    if (pxBuddy->m_fHealth < 0.01f && pxBuddy->m_eCharacterType != m_eCharacterType)
                        Simp_Game_Core::RequestDeathFail();
                }
            }
        }
    }
}

void Simp_ServerEntity_Player::SetActive(const bool bActive, const bool bForce)
{
    Simp_ServerEntity_Actor::SetActive(bActive, bForce);
    if (m_pxDynamicObject)
        m_pxDynamicObject->SetIgnore(true);
}

// Max health for the health level.
float Simp_ServerEntity_Player::GetMaxHealthPoints()
{
    return m_pxMetrics->m_afHealthValues[Simp_PlayerUpgrades::m_xFlags.m_uHealthLevel];
}

// Runs the actor, counts down immunity. While human, picks the use target: highest-priority usable object the player
// can use, else a buddy, player or mob member it can revive. Client told when the Simpson a usable object needs
// changes. Berserk drains power; full power keeps it at max.
void Simp_ServerEntity_Player::Update()
{
    Simp_ServerEntity_Actor::Update();
    if (m_fImmunityTimer > 0.0f)
        m_fImmunityTimer -= Asura_Timers::s_fGameTime;
    if (IsActive()) {
        m_uUseGuid = ASURA_GUID_UNREGISTERED;
        if (!m_bIsDazed) {
            unsigned int uBestPriority = 0;
            unsigned int uSimpsonNeeded = 0;
            for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_UsableObject> xUseIt(&Simp_ServerEntity_UsableObject::s_xList);
                 !xUseIt.Done(); xUseIt.Next()) {
                const Simp_ServerEntity_UsableObject *pxUsable = xUseIt.GetCurrent();
                if (pxUsable && pxUsable->CanUse(this, &uSimpsonNeeded) && pxUsable->GetPriority() > uBestPriority) {
                    m_uUseGuid = pxUsable->Guid;
                    uBestPriority = pxUsable->GetPriority();
                }
            }
            if (m_uUseGuid == ASURA_GUID_UNREGISTERED || uSimpsonNeeded) {
                for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies); !xIt.Done();
                     xIt.Next()) {
                    const Simp_ServerActor_NPC *pxBuddy = xIt.GetCurrent();
                    if (pxBuddy && pxBuddy->CanBeRevived(this)) {
                        m_uUseGuid = pxBuddy->Guid;
                        uSimpsonNeeded = 0;
                        break;
                    }
                }
                for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Player> xIt(&s_xList); !xIt.Done(); xIt.Next()) {
                    const Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
                    if (pxPlayer && pxPlayer->CanBeRevived(this)) {
                        m_uUseGuid = pxPlayer->Guid;
                        uSimpsonNeeded = 0;
                        break;
                    }
                }
                if (m_uUseGuid == ASURA_GUID_UNREGISTERED) {
                    for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xMob); !xIt.Done();
                         xIt.Next()) {
                        const Simp_ServerActor_NPC *pxMember = xIt.GetCurrent();
                        if (pxMember && pxMember->CanBeRevived(this)) {
                            m_uUseGuid = pxMember->Guid;
                            uSimpsonNeeded = 0;
                            break;
                        }
                    }
                }
            }
            if (uSimpsonNeeded != m_uUsableSimpsonNeeded) {
                Asura_Message *pxThoughtBubbleMsg = Asura_Network::CreateMessage(SIMP_MSGID_USABLE_SIMPSON_NEEDED, sizeof(Simp_Msg_UsableSimpsonNeeded), 0, 0);
                if (pxThoughtBubbleMsg) {
                    Simp_Msg_UsableSimpsonNeeded *pxData = (Simp_Msg_UsableSimpsonNeeded *)pxThoughtBubbleMsg->GetData();
                    pxData->m_bNeeded = uSimpsonNeeded != 0;
                    if (uSimpsonNeeded)
                        pxData->m_uIconID = uSimpsonNeeded + 3;
                    Send(pxThoughtBubbleMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
                }
                m_uUsableSimpsonNeeded = uSimpsonNeeded;
            }
        }
        if (m_bBerserkModeActive) {
            m_fPower -= s_fBerserkPowerCountdownRate * Asura_Timers::GetGameTimeSlice();
            if (m_fPower <= 0.0f) {
                m_fPower = 0.0f;
                m_bBerserkModeActive = false;
            }
        }
        if (s_bFullPower)
            m_fPower = m_fInitialHealth;
    }
}

void Simp_ServerEntity_Player::MakeClientUpdateMessage()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(91, sizeof(Simp_Message_Player_ClientUpdate), Classification, 0);
    if (pxMsg) {
        ((Simp_Message_Player_ClientUpdate *)pxMsg->m_pData)->FillIn_Player(this);
        Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

// Buddies playing this player's Simpson and the other Simpson.
void Simp_ServerEntity_Player::FindBuddyPointers(const Simp_ServerEntity_Player *pxPlayer,
                                                 Simp_ServerActor_NPC **ppxSameBuddy,
                                                 Simp_ServerActor_NPC **ppxOtherBuddy)
{
    *ppxSameBuddy = 0;
    *ppxOtherBuddy = 0;
    for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies); !xIt.Done(); xIt.Next()) {
        Simp_ServerActor_NPC *pxBuddy = xIt.GetCurrent();
        if (pxBuddy->m_eCharacterType == pxPlayer->m_eCharacterType)
            *ppxSameBuddy = pxBuddy;
        else
            *ppxOtherBuddy = pxBuddy;
    }
}

// Tells every mob member in follow mode to follow the actor.
void Simp_ServerEntity_Player::SetMobToFollowActor(unsigned int uGuid) const
{
    for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xMob); !xIt.Done(); xIt.Next()) {
        Simp_ServerActor_NPC *pxMember = xIt.GetCurrent();
        if (pxMember && pxMember->m_bIsInMob) {
            Asura_Message *pxMsg =
                Asura_Network::CreateMessage(SIMP_MSGID_FOLLOW_ACTOR, sizeof(Axon_Msg_Create_Behaviour_WithGuid), 0, 0);
            if (pxMsg) {
                Axon_Msg_Create_Behaviour_WithGuid *pxData = (Axon_Msg_Create_Behaviour_WithGuid *)pxMsg->GetData();
                if (pxData) {
                    pxData->m_uGuid = uGuid;
                    pxMsg->To = pxMember->Guid;
                    pxMsg->From = Guid;
                    Asura_Network::Send(pxMsg, true, true);
                }
            }
        }
    }
}

// Player playing the meta guid's Simpson (2010 / 2020 Homer, 2011 / 2021 Bart, 2012 / 2022 Lisa, 2013 / 2023
// Marge).
Simp_ServerEntity_Player *Simp_ServerEntity_Player::FindPlayerForMetaGUID(unsigned int uMetaGuid)
{
    unsigned short usClassification;
    switch (uMetaGuid) {
    case SIMP_GUID_HOMER:
    case SIMP_GUID_HOMER_PLAYER:
        usClassification = SIMP_ENTITYCLASS_HOMER;
        break;
    case SIMP_GUID_BART:
    case SIMP_GUID_BART_PLAYER:
        usClassification = SIMP_ENTITYCLASS_BART;
        break;
    case SIMP_GUID_LISA:
    case SIMP_GUID_LISA_PLAYER:
        usClassification = SIMP_ENTITYCLASS_LISA;
        break;
    case SIMP_GUID_MARGE:
    case SIMP_GUID_MARGE_PLAYER:
        usClassification = SIMP_ENTITYCLASS_MARGE;
        break;
    default:
        return 0;
    }
    for (Asura_Hashed_List_It<Simp_ServerEntity_Player> xIt(&s_xList); !xIt.Done(); xIt.Next()) {
        Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
        if (usClassification == pxPlayer->Classification)
            return pxPlayer;
    }
    return 0;
}

// The player a new network player takes. In the hot-seat games, only the current hot-seat player's. Otherwise an
// unowned player (when not loading). When loading, the one it owned, else the first or second local player (the one
// whose Simpson it last played).
Simp_ServerEntity_Player *Simp_ServerEntity_Player::FindPlayerForNewNetworkPlayerGUID(unsigned int uNetworkPlayerGUID,
                                                                                      bool bLoading)
{
    if (IsHotSeatGame() && Simp_Score_System::s_iCurrentHotSeatPlayer + 1000 != uNetworkPlayerGUID)
        return 0;
    Simp_ServerEntity_Player *pxPlayer = 0;
    if (bLoading) {
        if (Simp_Settings::s_uNumberOfLocalPlayers == 1) {
            for (Asura_Hashed_List_It<Simp_ServerEntity_Player> xIt(&s_xList); !xIt.Done(); xIt.Next()) {
                if (xIt.GetCurrent()->m_eCharacterType != 6 && uNetworkPlayerGUID == xIt.GetCurrent()->m_uOwnerGUID) {
                    pxPlayer = xIt.GetCurrent();
                    break;
                }
            }
        }
        if (!pxPlayer) {
            if (IsHotSeatGame()) {
                pxPlayer = FindEntity(2000);
            } else {
                Simp_ServerEntity_Player *pxFirst = FindEntity(2000);
                Simp_ServerEntity_Player *pxSecond = FindEntity(2001);
                if (!pxSecond)
                    return pxFirst;
                if (s_uPlayer1LastCharacterType == pxFirst->Classification ||
                    s_uPlayer0LastCharacterType == pxSecond->Classification) {
                    pxPlayer = pxSecond;
                } else {
                    pxPlayer = pxFirst;
                    pxFirst = pxSecond;
                }
                pxPlayer = uNetworkPlayerGUID == 1000 ? pxPlayer : pxFirst;
            }
        }
    } else {
        for (Asura_Hashed_List_It<Simp_ServerEntity_Player> xIt(&s_xList); !xIt.Done(); xIt.Next()) {
            if (xIt.GetCurrent()->m_eCharacterType != 6 && xIt.GetCurrent()->m_uOwnerGUID == ASURA_GUID_UNREGISTERED) {
                pxPlayer = xIt.GetCurrent();
                break;
            }
        }
        if (!pxPlayer || pxPlayer->IsActive())
            pxPlayer = 0;
    }
    return pxPlayer;
}

// Player the controller owns.
Simp_ServerEntity_Player *Simp_ServerEntity_Player::FindPlayerControlledBy(unsigned int uOwnerGUID)
{
    for (Asura_Hashed_List_It<Simp_ServerEntity_Player> xIt(&s_xList); !xIt.Done(); xIt.Next()) {
        Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
        if (uOwnerGUID == pxPlayer->m_uOwnerGUID)
            return pxPlayer;
    }
    return 0;
}

// Death counts towards the game's deaths and ends berserk mode.
void Simp_ServerEntity_Player::MakeDeadByMessage(const Simp_Msg_Damage *pxMessage)
{
    Simp_ServerEntity_Actor::MakeDeadByMessage(pxMessage);
    Simp_Game_Core::IncrementDeaths();
    m_bBerserkModeActive = false;
}

void Simp_ServerEntity_Player::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"Player.ImmunityPowerupDuration", &s_fImmuneDuration, 0.1f, 600.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"Player.ImmuneToDamage", &s_bImmuneToDamage, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"Dialogue.LowHealthWarning", &s_fDialogueLowHealthWarning, 1.17549435e-38f,
                                 3.40282347e+38f, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"Player.FullPower", &s_bFullPower, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"Player.BerserkMinPowerPercent", &s_fBerserkMinPowerPercentage, 0.1f, 100.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"Player.BerserkDischargeRate", &s_fBerserkPowerCountdownRate, 0.1f, 25.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
}

// Immunity power-up: the HUD shows it, the client plays its effect, and the immunity timer starts.
void Simp_ServerEntity_Player::TriggerPowerUp()
{
    Simp_Player_HUD::DisplayInvincibilityInterrupt();
    Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_PFX_WITH_ID, sizeof(Simp_MsgData_PlayPFXWithID), Classification, 0);
    if (pxMsg) {
        Simp_MsgData_PlayPFXWithID *pxData = (Simp_MsgData_PlayPFXWithID *)pxMsg->GetData();
        pxData->m_uPFXEffectHash = 0xc385661f;    // "Gen_Invincibility_Start_E"
        pxData->m_uMarkerHash = 0;
        pxData->m_bAttach = true;
        pxData->m_iID = 50067;
        pxMsg->From = Guid;
        Send(pxMsg, Guid);
    }
    m_fImmunityTimer = s_fImmuneDuration;
}

bool Simp_ServerEntity_Player::IsImmune()
{
    bool bImmune = false;
    if (s_bImmuneToDamage || m_fImmunityTimer > 0.0f)
        bImmune = true;
    return bImmune;
}

// Immunity effect shows once the power-up has run for the display threshold.
bool Simp_ServerEntity_Player::ShouldDisplayImmunityPFX()
{
    if (IsImmune())
        return m_fImmunityTimer < s_fImmuneDuration - s_fImmunityEffectDisplayThreshold;
    return false;
}

bool Simp_ServerEntity_Player::IsImmunityRunningOut()
{
    bool bRunningOut = false;
    if (m_fImmunityTimer > 0.0f && m_fImmunityTimer < s_fImmunityRunningOutThreshold)
        bRunningOut = true;
    return bRunningOut;
}

void Simp_ServerEntity_Player::UsePower(const float fPower)
{
    m_fPower = Asura_Maths::Max(m_fPower - fPower, 0.0f);
}

// Collected power, capped at the maximum. The HUD and the pickup effect show it.
void Simp_ServerEntity_Player::AddPower(const float fPower)
{
    Simp_Player_HUD::DisplayPowerCollectionInterrupt();
    m_fPower = Asura_Maths::Min(m_fPower + fPower, m_fInitialHealth);
    PlayPowerPickupPFX();
}

void Simp_ServerEntity_Player::PlayPowerPickupPFX()
{
    Simp_MsgData_PlayPFXWithID *pxData;
    Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_PFX_WITH_ID, sizeof(Simp_MsgData_PlayPFXWithID), Classification, 0);
    if (pxMsg) {
        pxData = (Simp_MsgData_PlayPFXWithID *)pxMsg->GetData();
        pxData->m_uPFXEffectHash = GetPowerPickupPFX();
        pxData->m_uMarkerHash = 0;
        pxData->m_bAttach = true;
        pxData->m_iID = 50066;
        pxMsg->From = Guid;
        Send(pxMsg, Guid);
    }
}

unsigned int Simp_ServerEntity_Player::GetPowerPickupPFX()
{
    return 0;
}

// Berserk mode needs the client player out of its other moves (or in its idle move) and enough power. Starts the
// berserk move.
void Simp_ServerEntity_Player::RequestBerserk()
{
    if (!m_bBerserkModeActive) {
        const Simp_ClientEntity_Player *pxClientPlayer = Simp_ClientEntity_Player::FindEntity(Guid);
        if (pxClientPlayer) {
            if ((!pxClientPlayer->m_pxMovementSystem || !pxClientPlayer->m_pxMovementSystem->IsMoveInProgress() ||
                 pxClientPlayer->m_pxMovementSystem->m_pxCurrentMove->m_uHash == 0x6bf41327) &&    // "Simp_Move_Melee_Idle"
                m_fPower >= 0.01f * (s_fBerserkMinPowerPercentage * GetInitialHealth())) {
                m_bBerserkModeActive = true;
                Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Start), 0, 0);
                if (pxMessage) {
                    Simp_Msg_Move_Start *pxStart = (Simp_Msg_Move_Start *)pxMessage->GetData();
                    if (pxStart) {
                        pxStart->m_uID = 0x90b09eca;    // "Simp_Move_GoBerserk"
                        pxStart->m_bFromPlayerSystem = false;
                        pxStart->m_bForceAbort = true;
                        pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
                        pxMessage->From = Guid;
                        pxMessage->UseGuaranteedDelivery();
                        Asura_Network::Send(pxMessage, true, true);
                    }
                }
            }
        }
    }
}

float Simp_ServerEntity_Player::GetFadeOutTime()
{
    return 0.05f;
}

float Simp_ServerEntity_Player::GetFadeInTime()
{
    return 0.3f;
}

// Starts a switch from one player to the other. The other Simpson's buddy is told to wait, and the screen fades out.
void Simp_ServerEntity_Player::BeginPlayerSwitch(const Simp_ServerEntity_Player *pxFrom,
                                                 const Simp_ServerEntity_Player *pxTo)
{
    if (!pxFrom || !pxTo)
        return;
    if (pxFrom != pxTo) {
        Simp_ServerActor_NPC *pxSameBuddy, *pxOtherBuddy;
        FindBuddyPointers(pxFrom, &pxSameBuddy, &pxOtherBuddy);
        if (pxOtherBuddy) {
            Asura_Message *pxMessage = Asura_Network::CreateMessage(42, sizeof(Axon_Msg_Set_Paused), 0, 0);
            if (pxMessage) {
                ((Axon_Msg_Set_Paused *)pxMessage->GetData())->m_bPause = true;
                pxMessage->From = pxFrom->Guid;
                pxMessage->To = pxOtherBuddy->Guid;
                Asura_Network::Send(pxMessage, true, true);
            }
        }
        if (!Simp_Game_Core::FadingOut(0))
            Simp_Game_Core::FadeOut(0, GetFadeOutTime());
        s_ePlayerSwitchState = 1;
        s_uSwitchFromGuid = pxFrom->Guid;
        s_uSwitchToGuid = pxTo->Guid;
    }
}

// Player switch: fade out (1), swap the players under the faded screen (2, or once a cutscene gives the camera
// back), fade in (3).
void Simp_ServerEntity_Player::UpdatePlayerSwitch()
{
    if (!s_ePlayerSwitchState)
        return;
    const int &eCurrentState = s_ePlayerSwitchState;
    int eOldState = eCurrentState;
    switch (eOldState) {
    case SIMP_HOMER_FAT_BALL:
    case SIMP_HOMER_HELIUM_BALL:
        if (Simp_Game_Core::FadeFinished(0) || Asura_Render::s_bCutsceneHasCameraControl) {
            int eNewState = 0;
            if (eOldState == 1)
                eNewState = 2;
            s_ePlayerSwitchState = eNewState;
        }
        break;
    case SIMP_HOMER_GUMMI:
        if (!Asura_Render::s_bCutsceneHasCameraControl)
            s_ePlayerSwitchState = 3;
        break;
    default:
        CancelPlayerSwitch();
        return;
    }
    if (s_ePlayerSwitchState != eOldState) {
        switch (s_ePlayerSwitchState) {
        case 2: {
            Simp_ServerEntity_Player *pxFrom = s_xList.FindEntity(s_uSwitchFromGuid, false);
            Simp_ServerEntity_Player *pxTo = s_xList.FindEntity(s_uSwitchToGuid, false);
            if (pxFrom && pxTo) {
                pxFrom->m_fImmunityTimer = 0.0f;
                Simp_ServerActor_NPC *pxSameBuddy, *pxOtherBuddy;
                FindBuddyPointers(pxFrom, &pxSameBuddy, &pxOtherBuddy);
                if (pxOtherBuddy) {
                    Asura_Message *pxMessage = Asura_Network::CreateMessage(42, sizeof(Axon_Msg_Set_Paused), 0, 0);
                    if (pxMessage) {
                        ((Axon_Msg_Set_Paused *)pxMessage->GetData())->m_bPause = false;
                        pxMessage->From = pxFrom->Guid;
                        pxMessage->To = pxOtherBuddy->Guid;
                        Asura_Network::Send(pxMessage, true, true);
                    }
                }
                pxTo->SetUnderHumanControl(pxFrom->m_uOwnerGUID, pxFrom, true);
                pxTo->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_FROM_ACTIVEPC_CHAR_SWITCH);
            }
            s_uSwitchToGuid = 999;
            s_uSwitchFromGuid = 999;
            if (Asura_Render::s_bCutsceneHasCameraControl)
                Simp_Game_Core::FadeIn(0, 0.0f);
            break;
        }
        case 3:
            Simp_Game_Core::FadeIn(0, GetFadeInTime());
            break;
        case 0:
            break;
        default:
            CancelPlayerSwitch();
            break;
        }
    }
}

// A teleport that informs the clients leaves a healthy player standing, and puts one with no health back into its
// dazed move.
void Simp_ServerEntity_Player::TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation,
                                          bool bInformClients)
{
    Simp_ServerEntity_Actor::TeleportTo(xPosition, xOrientation, bInformClients);
    if (bInformClients) {
        if (m_fHealth < 0.01f) {
            m_bIsDazed = true;
            Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Start), 0, 0);
            if (pxMessage) {
                Simp_Msg_Move_Start *pxStart = (Simp_Msg_Move_Start *)pxMessage->GetData();
                if (pxStart) {
                    pxStart->m_uID = 0xeaf926ae;    // "Simp_Move_KnockdownDazed"
                    pxStart->m_uMsgFlags = 0;
                    pxStart->m_uStartFlags = 0;
                    pxStart->m_bForceAbort = true;
                    pxStart->m_xDirection.Zero();
                }
                pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
                pxMessage->From = Guid;
                pxMessage->UseGuaranteedDelivery();
                Asura_Network::Send(pxMessage, true, true);
            }
        } else {
            m_bIsDazed = false;
        }
    }
}

Asura_Vector_3 Simp_ServerEntity_Player::GetRumblerPosition()
{
    return *GetPosition();
}
