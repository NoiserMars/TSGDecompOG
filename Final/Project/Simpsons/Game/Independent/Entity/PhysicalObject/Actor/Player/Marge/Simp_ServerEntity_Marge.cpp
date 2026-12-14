// Server Marge: a player with a mob. Recruit sends a recruit message to every mobable NPC within the recruit radius
// and the cone in front of her and adds it to the mob. Order: nearest free member (else any member that takes it)
// goes at a target. Mob saved into / restored from the level-transition data. Maggie created on the first update,
// moved to Marge's Maggie respawn point when deployed.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_Marge.h"
#include "Simp_ServerEntity_Maggie.h"
#include "Simp_ServerEntity_Respawn.h"
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_Marge_Message.h"
#include "Simp_PlayerUpgrades.h"
#include "Asura_Blueprint_System.h"
#include "Asura_Physics_Object.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_CommandConsole.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "MSL_math.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The Marge list uses its own ctor/dtor (4 buckets).
template <> inline Asura_Hashed_List<Simp_ServerEntity_Marge>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Marge> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Marge>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Simp_ServerEntity_Marge> Simp_ServerEntity_Marge::s_xList;
float Simp_ServerEntity_Marge::s_fMobRecruitRadius = 10.0f;
float Simp_ServerEntity_Marge::s_fMobRecruitAngleInDegrees = 135.0f;
bool Simp_ServerEntity_Marge::s_bActivateTransitionalMobMembers;

// Virtual bases get the guid and bounding-box index -1, the player base the invalid guid (999). Maggie is carried,
// so no respawn point. Then the classification, the list entry, and the recruit radius for the mob upgrade level.
Simp_ServerEntity_Marge::Simp_ServerEntity_Marge(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerEntity_Player(999),
      m_eMaggieState(SIMP_MARGE_MAGGIE_CARRIED), m_uMaggieStart(999)
{
    Classification = SIMP_ENTITYCLASS_MARGE;
    s_xList.AddToList(this);
    s_fMobRecruitRadius = Simp_PlayerUpgrades::GetMargeMobLevel() == 1 ? 10.0f : 16.0f;
}

Simp_ServerEntity_Marge::~Simp_ServerEntity_Marge()
{
    s_xList.RemoveFromList(this);
}

// Player update, then the low-health line while enabled (re-armed above the threshold, played once at or below it).
// Maggie is created from her blueprint if she doesn't exist. The console switch activates the transitional mob.
void Simp_ServerEntity_Marge::Update()
{
    Simp_ServerEntity_Player::Update();

    if (m_bDialogueLowHealthEnabled) {
        if (!m_bDialogueLowHealthCanPlay && m_fHealth > s_fDialogueLowHealthWarning)
            m_bDialogueLowHealthCanPlay = true;
        if (m_bDialogueLowHealthCanPlay && m_fHealth <= s_fDialogueLowHealthWarning) {
            PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_LOWHEALTH_MARGE);
            m_bDialogueLowHealthCanPlay = false;
        }
    }

    if (!FindAttractorParent(Simp_ServerEntity_Maggie::s_xList, 2004)) {
        Simp_ServerEntity_Maggie *pxMaggie = new Simp_ServerEntity_Maggie(2004);
        if (pxMaggie) {
            pxMaggie->m_uActorBlueprintHashID = 0x973783af;    // "Player Maggie"
            Asura_Blueprint *pxBlueprint;
            if (Asura_Blueprint_System::GetBlueprint(0x3471fb4b, pxMaggie->m_uActorBlueprintHashID, pxBlueprint)) {    // "Actor Blueprints"
                pxMaggie->InitialiseFromBlueprint(*pxBlueprint);
                pxMaggie->SetIsTargetable(false);
            }
            Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
            if (pxMsg)
                Send(pxMsg, pxMaggie->Guid);
        }
    }

    if (s_bActivateTransitionalMobMembers == true) {
        ActivateTransitionalMobMembers();
        s_bActivateTransitionalMobMembers = false;
    }
}

// - 0x8058: recruit (when the mob is unlocked), forwarded to the clients.
// - 0x8059: an order at a target (when the mob is unlocked), forwarded to the clients.
// - 0x8051: Marge's command message. A change of Maggie's state either deploys Maggie at her respawn point (and
//   tells Maggie her controller) or picks her up again.
// - 0x8017: Maggie's respawn point, with Marge's line; forwarded.
// - 0x8018: forwarded.
bool Simp_ServerEntity_Marge::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage)
        return false;
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_MOB_RECRUIT:
        if (Simp_PlayerUpgrades::m_xFlags.m_bMargMobPermitted == 1) {
            IssueMobRecruit();
            Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
        }
        return true;
    case SIMP_MSGID_MOB_ORDER:
        if (Simp_PlayerUpgrades::m_xFlags.m_bMargMobPermitted == 1) {
            const unsigned int *puTargetGuid = (const unsigned int *)pxMessage->m_pData;
            if (puTargetGuid) {
                if (*puTargetGuid != 999)
                    IssueMobOrder(*puTargetGuid);
                Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
            }
        }
        return true;
    case SIMP_MSGID_PLAYER_COMMAND: {
        const Simp_ClientEntity_Marge_CommandMessage *pxCommand =
            (const Simp_ClientEntity_Marge_CommandMessage *)pxMessage->m_pData;
        if (pxCommand) {
            HandlePlayerCommandMessage(pxCommand);
            if (m_eMaggieState != pxCommand->m_eMaggieState) {
                if (pxCommand->m_eMaggieState == SIMP_MARGE_MAGGIE_DEPLOYED) {
                    m_eAllegiance = SIMP_ALLEGIANCE_CIVILIAN;
                    Simp_ServerEntity_Maggie *pxMaggie = FindAttractorParent(Simp_ServerEntity_Maggie::s_xList, 2004);
                    Simp_ServerEntity_Respawn *pxRespawn = Simp_ServerEntity_Respawn::FindEntity(m_uMaggieStart);
                    if (pxRespawn && pxMaggie)
                        pxMaggie->TeleportTo(pxRespawn->GetPosition(), pxRespawn->GetOrientation(), true);
                    Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAYER_OWNERSHIP, 8, 0, 0);
                    if (pxMsg) {
                        pxMsg->From = Guid;
                        unsigned int *puController = (unsigned int *)pxMsg->m_pData;
                        pxMsg->To = 2004;
                        *puController = m_uOwnerGUID;
                        Asura_Network::Send(pxMsg, true, true);
                    }
                    m_fImmunityTimer = 0.0f;
                } else if (m_eMaggieState == SIMP_MARGE_MAGGIE_DEPLOYED) {
                    m_eAllegiance = SIMP_ALLEGIANCE_PLAYER;
                    Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAYER_OWNERSHIP, 8, 0, 0);
                    if (pxMsg) {
                        pxMsg->From = Guid;
                        unsigned int *puController = (unsigned int *)pxMsg->m_pData;
                        pxMsg->To = 2004;
                        *puController = 999;
                        Asura_Network::Send(pxMsg, true, true);
                    }
                }
                m_eMaggieState = pxCommand->m_eMaggieState;
            }
        }
        return true;
    }
    case SIMP_MSGID_DEPLOY_MAGGIE: {
        const unsigned int *puRespawnGuid = (const unsigned int *)pxMessage->m_pData;
        if (puRespawnGuid) {
            m_uMaggieStart = *puRespawnGuid;
            PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MAGGIE_ACTIVATED);
        }
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
        return true;
    }
    case SIMP_MSGID_FETCH_MAGGIE:
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
        return true;
    }
    return Simp_ServerEntity_Player::HandleMessage(pxMessage);
}

// Each mob member's id into the snapshot.
bool Simp_ServerEntity_Marge::HandleTransitionSave(unsigned int *puMobsters, unsigned int) const
{
    unsigned int uMobsterIndex = 0;
    for (Asura_List_ConstIt<Simp_ServerActor_NPC> xIt(m_xMobList); !xIt.Done(); xIt.Next())
        puMobsters[uMobsterIndex++] = xIt.GetCurrent()->m_uSkinID;
    return true;
}

// Each saved member is the transitional mob member with its id. It gets activated and recruited again.
bool Simp_ServerEntity_Marge::HandleTransitionLoad(const unsigned int *puMobsters, unsigned int uMaxMobMembers)
{
    for (unsigned int uMobsterIndex = 0; uMobsterIndex < uMaxMobMembers; ++uMobsterIndex) {
        if (puMobsters[uMobsterIndex]) {
            Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xList);
            while (!xIt.Done()) {
                Simp_ServerActor_NPC *pxNPC = xIt.GetCurrent();
                if (pxNPC && puMobsters[uMobsterIndex] == pxNPC->GetSkinID() && pxNPC->m_bIsTransitionalMobMember == 1 &&
                    !pxNPC->m_bIsInMob) {
                    Asura_Message *pxMobActivateMsg = Asura_Network::CreateMessage(ASURA_MSG_ACTIVATE, 0, 0, 0);
                    if (pxMobActivateMsg)
                        Send(pxMobActivateMsg, pxNPC->Guid);
                    Asura_Message *pxMobRecruitMsg = Asura_Network::CreateMessage(SIMP_MSGID_MOB_RECRUIT, 0, 0, 0);
                    if (pxMobRecruitMsg) {
                        Send(pxMobRecruitMsg, pxNPC->Guid);
                        m_xMobList.PushHead(pxNPC);
                    }
                    break;
                }
                xIt.Next();
            }
        }
    }
    return true;
}

void Simp_ServerEntity_Marge::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"Marge.ActivateTransitionalMobMembers", &s_bActivateTransitionalMobMembers,
                                 (Asura_CommandConsole::REMOVE)1, 0);
}

bool Simp_ServerEntity_Marge::ActivateTransitionalMobMembers()
{
    for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xList); !xIt.Done(); xIt.Next()) {
        Simp_ServerActor_NPC *pxNPC = xIt.GetCurrent();
        if (pxNPC && pxNPC->m_bIsTransitionalMobMember == 1 && !pxNPC->m_bIsInMob) {
            Asura_Message *pxMobActivateMsg = Asura_Network::CreateMessage(ASURA_MSG_ACTIVATE, 0, 0, 0);
            if (pxMobActivateMsg)
                Send(pxMobActivateMsg, pxNPC->Guid);
            Asura_Message *pxMobRecruitMsg = Asura_Network::CreateMessage(SIMP_MSGID_MOB_RECRUIT, 0, 0, 0);
            if (pxMobRecruitMsg) {
                Send(pxMobRecruitMsg, pxNPC->Guid);
                m_xMobList.PushHead(pxNPC);
            }
            Asura_CommandConsole::Printf(L"Transitional mob member %i recruited", pxNPC->Guid);
        }
    }
    return true;
}

// Marge's line for the target. Then the nearest free member takes the order with its own line (ranged when far
// enough, at the top mob level, against an NPC), else any member that takes it.
void Simp_ServerEntity_Marge::IssueMobOrder(unsigned int uTargetGuid)
{
    Simp_ServerEntity_DestructibleObject *pxDestructible = Simp_ServerEntity_DestructibleObject::FindEntity(uTargetGuid);
    if (!pxDestructible || (pxDestructible && pxDestructible->m_bIsMobTarget && !pxDestructible->IsDead())) {
        if (!pxDestructible) {
            PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBLEADER_ATTACK_ENEMY);
        } else {
            switch (pxDestructible->m_uMobTargetType) {
            case 0:
                PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBLEADER_DESTROY_OBJECT);
                break;
            case 1:
            case 3:
                PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBLEADER_BUILD_OBJECT);
                break;
            case 2:
                PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBLEADER_WAIT_THERE);
                break;
            }
        }

        Simp_ServerActor_NPC *pxMobster = Simp_ServerActor_NPC::FindEntity(FindNearestAvailableMobMemberToTarget(uTargetGuid));
        if (pxMobster && !pxMobster->IsCarringOutMobOrder()) {
            Asura_Vector_3 xDistance = *pxMobster->GetPosition();
            Simp_ServerActor_NPC *pxTarget = Simp_ServerActor_NPC::FindEntity(uTargetGuid);
            if (pxTarget)
                xDistance -= *pxTarget->GetPosition();
            else
                xDistance.Zero();
            bool bUseRangedAttack = false;
            if (xDistance.MagnitudeSquared() > pxMobster->GetWeaponData(3)->m_fMinDistance * pxMobster->GetWeaponData(3)->m_fMinDistance &&
                Simp_PlayerUpgrades::GetMargeMobLevel() == 2 && pxTarget)
                bUseRangedAttack = true;
            pxMobster->m_bMobRangedAttackRequested = bUseRangedAttack;
            if (pxMobster->HandleMobOrder(uTargetGuid)) {
                if (pxDestructible) {
                    switch (pxDestructible->m_uMobTargetType) {
                    case 0:
                        pxMobster->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBMEMBER_GO_DESTROY_OBJECT);
                        break;
                    case 1:
                    case 3:
                        pxMobster->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBMEMBER_GO_BUILD_OBJECT);
                        break;
                    case 2:
                        pxMobster->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBMEMBER_GO_WAIT);
                        break;
                    }
                    pxDestructible->m_bRecallAllMobMembers = false;
                } else {
                    pxMobster->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBMEMBER_GO_ATTACK_ENEMY);
                }
                return;
            }
        }

        for (Asura_List_ConstIt<Simp_ServerActor_NPC> xIt(m_xMobList); !xIt.Done(); xIt.Next()) {
            Simp_ServerActor_NPC *pxMember = const_cast<Simp_ServerActor_NPC *>(xIt.GetCurrent());
            if (pxMember && pxMember->HandleMobOrder(uTargetGuid))
                return;
        }
    }
}

// Every active, living, mobable NPC within the recruit radius and recruit cone in front of Marge gets a recruit
// message and joins the mob, with Marge's line. Skips dazed, transitional and already-in-mob NPCs.
void Simp_ServerEntity_Marge::IssueMobRecruit()
{
    s_fMobRecruitRadius = Simp_PlayerUpgrades::GetMargeMobLevel() == 1 ? 10.0f : 16.0f;
    for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xList); !xIt.Done(); xIt.Next()) {
        Simp_ServerActor_NPC *pxNPC = xIt.GetCurrent();
        if (pxNPC && pxNPC->m_bIsActive && !pxNPC->IsDead() && !pxNPC->IsDestroyed() && pxNPC->m_bIsMobable &&
            !pxNPC->m_bIsDazed && !pxNPC->m_bIsTransitionalMobMember && !pxNPC->m_bIsInMob) {
            Asura_Vector_3 xMobable = *pxNPC->GetPosition();
            xMobable -= *GetPosition();
            if (xMobable.MagnitudeSquared() < s_fMobRecruitRadius * s_fMobRecruitRadius) {
                Asura_Vector_3 xForward(0.0f, 0.0f, 1.0f);
                xForward = xForward * *m_pxDynamicObject->GetOrientation();
                xMobable.Normalise();
                float fCosineAngle = xForward * xMobable;
                float fAbsAngle = Asura_Maths::Abs(57.2957795f * (float)acos(fCosineAngle));
                if (fAbsAngle <= s_fMobRecruitAngleInDegrees / 2.0f) {
                    Asura_Message *pxMobRecruitMsg = Asura_Network::CreateMessage(SIMP_MSGID_MOB_RECRUIT, 0, 0, 0);
                    if (pxMobRecruitMsg) {
                        Send(pxMobRecruitMsg, pxNPC->Guid);
                        m_xMobList.PushHead(pxNPC);
                        PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBLEADER_GATHER);
                    }
                }
            }
        }
    }
}

// Nearest mob member to the target (a destructible object or an NPC) that's free and not dazed.
unsigned int Simp_ServerEntity_Marge::FindNearestAvailableMobMemberToTarget(unsigned int uTargetGuid)
{
    unsigned int uNearestGuid = ASURA_GUID_UNREGISTERED;
    float fNearestDistanceSquared = 1e30f;
    for (Asura_List_ConstIt<Simp_ServerActor_NPC> xIt(m_xMobList); !xIt.Done(); xIt.Next()) {
        Simp_ServerActor_NPC *pxMobster = const_cast<Simp_ServerActor_NPC *>(xIt.GetCurrent());
        if (pxMobster && !pxMobster->IsCarringOutMobOrder() && !pxMobster->m_bIsDazed) {
            Asura_Vector_3 xDistance = *pxMobster->GetPosition();
            Simp_ServerEntity_DestructibleObject *pxDestructible =
                Simp_ServerEntity_DestructibleObject::FindEntity(uTargetGuid);
            if (pxDestructible) {
                xDistance -= *pxDestructible->GetPosition();
            } else {
                Simp_ServerActor_NPC *pxTarget = Simp_ServerActor_NPC::FindEntity(uTargetGuid);
                if (pxTarget)
                    xDistance -= *pxTarget->GetPosition();
            }
            if (xDistance.MagnitudeSquared() < fNearestDistanceSquared) {
                fNearestDistanceSquared = xDistance.MagnitudeSquared();
                uNearestGuid = pxMobster->Guid;
            }
        }
    }
    return uNearestGuid;
}

// Recruits the NPC if it's active, living, mobable, and not transitional or already in the mob.
void Simp_ServerEntity_Marge::ForceMobRecruit(unsigned int uNPCGuid)
{
    Simp_ServerActor_NPC *pxNPC = Simp_ServerActor_NPC::FindEntity(uNPCGuid);
    if (pxNPC && pxNPC->m_bIsActive && !pxNPC->IsDead() && !pxNPC->IsDestroyed() && pxNPC->m_bIsMobable &&
        !pxNPC->m_bIsTransitionalMobMember && !pxNPC->m_bIsInMob) {
        Asura_Message *pxMobRecruitMsg = Asura_Network::CreateMessage(SIMP_MSGID_MOB_RECRUIT, 0, 0, 0);
        if (pxMobRecruitMsg) {
            Send(pxMobRecruitMsg, uNPCGuid);
            m_xMobList.PushHead(pxNPC);
        }
    }
}

// Sends the Marge client update to the clients.
void Simp_ServerEntity_Marge::MakeClientUpdateMessage()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Simp_Message_Marge_ClientUpdate),
                                                        GetClassification(), 0);
    if (pxMsg) {
        ((Simp_Message_Marge_ClientUpdate *)pxMsg->m_pData)->FillIn_Marge(this);
        Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

unsigned int Simp_ServerEntity_Marge::GetPowerPickupPFX()
{
    return 0x9e08af59;    // "power_pickup_MARGE_E"
}
