// TSG server message handler: interaction triggers, level win/fail (Wii moment fails, normal level reloads its
// checkpoint), checkpoint saves w/ both players' respawn points, network player connect/disconnect, Homerball
// controls and Helium Homer, trophy room, player upgrades, cliches, destructibles, score, completed levels and
// tutorials, Marge's mob recruits, level timer, Moh flag map.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Score_System.h"
#include "Simp_PlayerProfile.h"
#include "Asura_Message.h"
#include "Asura_Maths.h"   // Asura_Maths::Min
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Asura_Network.h"                // Asura_MsgData_PlayerConnected / _PlayerDisconnected
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_PlayerUpgrades.h"
#include "Asura_HashedList.h"
#include "Simp_ServerEntity_Marge.h"
#include "Simp_ServerEntity_Homer.h"
#include "Simp_ServerEntity_Interactive.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_Player.h"
#include "Simp_Menus.h"
#include "Simp_Settings.h"
#include "Simp_Game_Core.h"
#include "Simp_Server.h"
#include "Simp_Messages.h"

// Network player handlers, defined after MessageHandler.
static void HandlePlayerConnection(const Asura_MsgData_PlayerConnected *pxData);
static void HandlePlayerDisconnection(const Asura_MsgData_PlayerDisconnected *pxData);

// Handles the project's server messages. 2000 / 2001 are the GUIDs of the two local player entities.
// NOTE: the original calls every header inline out of line in this one function, so inlining is off around it.
#pragma dont_inline on
void Simp_Server::MessageHandler(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID()) {
    case SIMP_MSGID_INTERACTION: {
        // Client message from an interaction trigger: the interaction.
        const SIMP_INTERACTION *peInteraction = (const SIMP_INTERACTION *)pxMessage->GetData();
        Simp_ServerEntity_InteractionTrigger::Trigger(*peInteraction);
        break;
    }
    case SIMP_MSGID_REQUEST_WIN:
        if (Simp_Settings::IsWiiMoment() || !Simp_Game_Core::IsDeathFailRequested())
        {
            Simp_Game_Core::RequestWin();
        }
        break;
    case SIMP_MSGID_REQUEST_FAIL:
        if (Simp_Settings::IsWiiMoment())
        {
            Simp_Game_Core::RequestFail();
        }
        else if (!Simp_Game_Core::IsDeathFailRequested())
        {
            Simp_Game_Core::RequestCheckpointLoad();
        }
        break;
    case SIMP_MSGID_CHECKPOINT_SAVE: {
        // Checkpoint. Sets both players' respawn points, then requests a checkpoint save.
        const Simp_MsgData_CheckpointSave *pxData = (const Simp_MsgData_CheckpointSave *)pxMessage->GetData();
        Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindEntity(2000);
        if (pxPlayer)
        {
            pxPlayer->SetRespawnGuid(pxData->m_uPlayer0RespawnGuid);
        }
        pxPlayer = Simp_ServerEntity_Player::FindEntity(2001);
        if (pxPlayer)
        {
            pxPlayer->SetRespawnGuid(pxData->m_uPlayer1RespawnGuid);
        }
        Simp_Game_Core::RequestCheckpointSave();
        break;
    }
    case ASURA_MSG_PLAYERCONNECTED:
        HandlePlayerConnection((const Asura_MsgData_PlayerConnected *)pxMessage->GetData());
        break;
    case ASURA_MSG_PLAYERDISCONNECTED:
        HandlePlayerDisconnection((const Asura_MsgData_PlayerDisconnected *)pxMessage->GetData());
        break;
    case SIMP_MSGID_HOMERBALL_CONTROLS: {
        // Homerball toggle, speed and calorie controls, for every Homer.
        const Simp_MsgData_HomerballControls *pxData = (const Simp_MsgData_HomerballControls *)pxMessage->GetData();
        Simp_ServerEntity_Homer::SetHomerballToggleControlForAllHomers(pxData->m_iToggleControl);
        Simp_ServerEntity_Homer::SetHomerballSpeedControlForAllHomers(pxData->m_iSpeedControl);
        Simp_ServerEntity_Homer::SetHomerballCalorieControlForAllHomers(pxData->m_iCalorieControl);
        break;
    }
    // Trophy room for the user of the sending interactive object, at that user's local player index (0 if any
    // lookup fails). The four cases each repeat the lookup.
    case SIMP_MSGID_OPEN_TROPHY_ROOM_CHARACTER_2: {
        unsigned int uFromGuid = pxMessage->GetFromGuid();
        Simp_ServerEntity_Interactive *pxInteractive = Simp_ServerEntity_Interactive::FindEntity(uFromGuid);
        unsigned int uPlayerIndex = 0;
        if (pxInteractive)
        {
            unsigned int uUser = pxInteractive->GetUser();
            const Simp_ClientEntity_Player *pxClientPlayer = Simp_ClientEntity_Player::FindEntity(uUser);
            if (pxClientPlayer)
            {
                unsigned int uOwnerGuid = pxClientPlayer->GetOwnerGuid();
                Simp_Player *pxPlayer = Simp_Player::FindEntity(uOwnerGuid);
                if (pxPlayer)
                {
                    uPlayerIndex = pxPlayer->GetLocalPlayerIndex();
                }
            }
        }
        Simp_Menus::OpenTrophyRoomMenu(MENU_CHARACTER_2, uPlayerIndex);
        break;
    }
    case SIMP_MSGID_OPEN_TROPHY_ROOM_CHARACTER_1: {
        unsigned int uFromGuid = pxMessage->GetFromGuid();
        Simp_ServerEntity_Interactive *pxInteractive = Simp_ServerEntity_Interactive::FindEntity(uFromGuid);
        unsigned int uPlayerIndex = 0;
        if (pxInteractive)
        {
            unsigned int uUser = pxInteractive->GetUser();
            const Simp_ClientEntity_Player *pxClientPlayer = Simp_ClientEntity_Player::FindEntity(uUser);
            if (pxClientPlayer)
            {
                unsigned int uOwnerGuid = pxClientPlayer->GetOwnerGuid();
                Simp_Player *pxPlayer = Simp_Player::FindEntity(uOwnerGuid);
                if (pxPlayer)
                {
                    uPlayerIndex = pxPlayer->GetLocalPlayerIndex();
                }
            }
        }
        Simp_Menus::OpenTrophyRoomMenu(MENU_CHARACTER_1, uPlayerIndex);
        break;
    }
    case SIMP_MSGID_OPEN_TROPHY_ROOM_CHARACTER_0: {
        unsigned int uFromGuid = pxMessage->GetFromGuid();
        Simp_ServerEntity_Interactive *pxInteractive = Simp_ServerEntity_Interactive::FindEntity(uFromGuid);
        unsigned int uPlayerIndex = 0;
        if (pxInteractive)
        {
            unsigned int uUser = pxInteractive->GetUser();
            const Simp_ClientEntity_Player *pxClientPlayer = Simp_ClientEntity_Player::FindEntity(uUser);
            if (pxClientPlayer)
            {
                unsigned int uOwnerGuid = pxClientPlayer->GetOwnerGuid();
                Simp_Player *pxPlayer = Simp_Player::FindEntity(uOwnerGuid);
                if (pxPlayer)
                {
                    uPlayerIndex = pxPlayer->GetLocalPlayerIndex();
                }
            }
        }
        Simp_Menus::OpenTrophyRoomMenu(MENU_CHARACTER_0, uPlayerIndex);
        break;
    }
    case SIMP_MSGID_OPEN_TROPHY_ROOM_CHARACTER_3: {
        unsigned int uFromGuid = pxMessage->GetFromGuid();
        Simp_ServerEntity_Interactive *pxInteractive = Simp_ServerEntity_Interactive::FindEntity(uFromGuid);
        unsigned int uPlayerIndex = 0;
        if (pxInteractive)
        {
            unsigned int uUser = pxInteractive->GetUser();
            const Simp_ClientEntity_Player *pxClientPlayer = Simp_ClientEntity_Player::FindEntity(uUser);
            if (pxClientPlayer)
            {
                unsigned int uOwnerGuid = pxClientPlayer->GetOwnerGuid();
                Simp_Player *pxPlayer = Simp_Player::FindEntity(uOwnerGuid);
                if (pxPlayer)
                {
                    uPlayerIndex = pxPlayer->GetLocalPlayerIndex();
                }
            }
        }
        Simp_Menus::OpenTrophyRoomMenu(MENU_CHARACTER_3, uPlayerIndex);
        break;
    }
    case SIMP_MSGID_HOMER_FULL_HELIUM:
        for (Asura_Hashed_List_It<Simp_ServerEntity_Homer> xIt(Simp_ServerEntity_Homer::GetList()); !xIt.Done(); xIt.Next())
        {
            Simp_ServerEntity_Homer *pxHomer = xIt.GetCurrent();
            pxHomer->ChangeBallState(SIMP_HOMER_HELIUM_BALL, true);
            pxHomer->SetHelium(1.0f);
        }
        break;
    case SIMP_MSGID_ADD_HELIUM: {
        const Simp_MsgData_AddHelium *pxData = (const Simp_MsgData_AddHelium *)pxMessage->GetData();
        if (pxData)
        {
            for (Asura_Hashed_List_It<Simp_ServerEntity_Homer> xIt(Simp_ServerEntity_Homer::GetList()); !xIt.Done();
                 xIt.Next())
            {
                Simp_ServerEntity_Homer *pxHomer = xIt.GetCurrent();
                pxHomer->ChangeBallState(SIMP_HOMER_HELIUM_BALL, true);
                if (pxHomer->GetHelium() < pxData->m_fMaximum / 100.0f)
                {
                    pxHomer->SetHelium(Asura_Maths::Min(pxData->m_fIncrease / 100.0f + pxHomer->GetHelium(),
                                                        pxData->m_fMaximum / 100.0f));
                }
            }
        }
        break;
    }
    case SIMP_MSGID_PLAYER_UPGRADES: {
        const Simp_MsgData_PlayerUpgrades *pxData = (const Simp_MsgData_PlayerUpgrades *)pxMessage->GetData();
        Simp_PlayerUpgrades::SetAllFlags(pxData->m_uAllFlags);
        Simp_PlayerUpgrades::SetMargeMobLevel(pxData->m_uMargeMobLevel);
        Simp_PlayerUpgrades::SetBartSlingshotLevel(pxData->m_uBartSlingshotLevel);
        Simp_PlayerUpgrades::SetBartGlideLevel(pxData->m_uBartGlideLevel);
        Simp_PlayerUpgrades::SetLisaSaxaphoneStunLevel(pxData->m_uLisaSaxaphoneStunLevel);
        Simp_ServerEntity_Homer::SetHomerballToggleControlForAllHomers(
            Simp_PlayerUpgrades::IsHomerballPermitted() == true ? 1 : 3);
        Simp_ServerEntity_Marge::s_fMobRecruitRadius = Simp_PlayerUpgrades::GetMargeMobLevel() == 1 ? 10.0f : 16.0f;
        for (Asura_Hashed_List_It<Simp_ServerEntity_Player> xIt(Simp_ServerEntity_Player::GetList()); !xIt.Done();
             xIt.Next())
        {
            Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
            if (pxPlayer)
            {
                pxPlayer->RefreshFromUpgrades();
            }
        }
        break;
    }
    case SIMP_MSGID_CLICHE_COLLECTED: {
        const unsigned int *puCliche = (const unsigned int *)pxMessage->GetData();
        Simp_PlayerProfile *xProfile = Simp_Settings::GetPlayerProfile(0);
        xProfile->SetClicheCollected(*puCliche, true);
        break;
    }
    case SIMP_MSGID_RECALL_MOB_MEMBERS: {
        Simp_ServerEntity_DestructibleObject *pxObject =
            Simp_ServerEntity_DestructibleObject::FindEntity(*(const unsigned int *)pxMessage->GetData());
        if (pxObject)
        {
            pxObject->RecallMobMembers();
        }
        break;
    }
    case SIMP_MSGID_ADD_SCORE_TO_ACTIVE_PLAYER: {
        const int *piScore = (const int *)pxMessage->GetData();
        Simp_Score_System::AddScoreToActivePlayer(*piScore);
        break;
    }
    case SIMP_MSGID_ADD_SCORE:
        Simp_Score_System::ProcessMessage((const Simp_Msg_Add_Score *)pxMessage->GetData());
        break;
    case SIMP_MSGID_COMPLETE_LEVEL: {
        const unsigned int *puLevel = (const unsigned int *)pxMessage->GetData();
        Simp_PlayerProfile *xProfile = Simp_Settings::GetPlayerProfile(0);
        xProfile->CompleteLevel(*puLevel);
        break;
    }
    case SIMP_MSGID_COMPLETE_TUTORIAL: {
        const unsigned int *puTutorial = (const unsigned int *)pxMessage->GetData();
        Simp_PlayerProfile *xProfile = Simp_Settings::GetPlayerProfile(0);
        xProfile->CompleteTutorial(*puTutorial);
        break;
    }
    case SIMP_MSGID_FORCE_MOB_RECRUIT: {
        const unsigned int *puNPCGuid = (const unsigned int *)pxMessage->GetData();
        for (Asura_Hashed_List_It<Simp_ServerEntity_Marge> xIt(Simp_ServerEntity_Marge::GetList()); !xIt.Done(); xIt.Next())
        {
            Simp_ServerEntity_Marge *pxMarge = xIt.GetCurrent();
            pxMarge->ForceMobRecruit(*puNPCGuid);
        }
        break;
    }
    case SIMP_MSGID_RESET_LEVEL_TIMER:
        Simp_Game_Core::SetLevelTimer(0.0f);
        break;
    case SIMP_MSGID_STORE_LEVEL_TIME: {
        Simp_PlayerProfile *xProfile = Simp_Settings::GetPlayerProfile(0);
        xProfile->SetLevelActualTime(Simp_Game_Core::GetLevelTimer());
        break;
    }
    case SIMP_MSGID_SET_OBJECT_PICKUP_ENABLED:
        // DOES_NOTHING: this message is accepted and ignored.
        break;
    case SIMP_MSGID_ENABLE_MOH_FLAG_MAP:
        Simp_Menus::EnableMoHFlagMap();
        break;
    }
}

#pragma dont_inline reset

// A connecting network player takes over a player actor. While the game initialises or loads checkpoint data, the
// actor isn't matched to its buddy.
static void HandlePlayerConnection(const Asura_MsgData_PlayerConnected *pxData)
{
    bool bLoading = false;
    unsigned int uPlayerGuid = pxData->PlayerGuid;
    if (Simp_Game_Core::IsInitialising() || Simp_Game_Core::IsLoadingCheckpointData())
    {
        bLoading = true;
    }
    Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindPlayerForNewNetworkPlayerGUID(uPlayerGuid, bLoading);
    if (pxPlayer)
    {
        pxPlayer->SetUnderHumanControl(uPlayerGuid, 0, !bLoading);
    }
}

// The disconnected player's actor goes back to AI control (owner 999).
static void HandlePlayerDisconnection(const Asura_MsgData_PlayerDisconnected *pxData)
{
    Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindPlayerControlledBy(pxData->PlayerGuid);
    if (pxPlayer)
    {
        pxPlayer->SetUnderHumanControl(999, 0, false);
    }
}
