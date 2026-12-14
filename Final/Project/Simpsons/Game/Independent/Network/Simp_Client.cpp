// TSG client message handler: camera shakes (rumble from the source entity's pos, or on player actor 2000's
// controller with no source), HUD triggers, tutorial text, the houses shown on the HUD, dialogue events. Events
// flagged 1 are skipped while the player is in combat.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: it's defined before the HUD tables of Simp_Platform_HUD_IDs.h are included, so it's constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Asura_Message.h"
#include "Asura_CombinedList.h"   // Asura_Entity_Renderable::FindEntity
#include "Axon_System.h"          // Axon_Project_System::IsEngagedInPlayerCombat
#include "Simp_ClientEntity_Player.h"
#include "Simp_Dialogue_Manager.h"
#include "Simp_Player_HUD.h"
#include "Simp_Rumble_System.h"
#include "Simp_Client.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Handles the project's client messages. No rumble is played for effect 14.
void Simp_Client::MessageHandler(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_START_CAMERA_SHAKE: {
        Simp_MsgData_StartCameraShake *pxData = (Simp_MsgData_StartCameraShake *)pxMessage->m_pData;
        Simp_ClientEntity_Player::StartShakeForAllPlayers(pxData->m_fAmplitude, pxData->m_fFrequency, pxData->m_fDuration,
                                                          pxData->m_uSourceGuid, pxData->m_fMaxDist);
        SimpRumbleEffect eRumbleEffect = pxData->m_eRumbleEffect;
        if (eRumbleEffect != 14) {
            Asura_Entity_Renderable *pxSource = Asura_Entity_Renderable::FindEntity(pxData->m_uSourceGuid);
            if (pxSource)
                Simp_Rumble_System::PlayRumble(pxData->m_eRumbleEffect, *pxSource->GetCurrentPosition());
            else if (pxData->m_uSourceGuid == ASURA_GUID_UNREGISTERED)
                Simp_Rumble_System::PlayRumble(eRumbleEffect, 2000);
        }
        break;
    }
    case SIMP_MSGID_SETUP_HUD_TRIGGER: {
        Simp_MsgData_SetupHUDTrigger *pxData = (Simp_MsgData_SetupHUDTrigger *)pxMessage->m_pData;
        Simp_Player_HUD::SetupHUDTrigger(pxData->m_uTriggerGUID, pxData->m_iWidgetStyle);
        break;
    }
    case SIMP_MSGID_DISPLAY_TUTORIAL_TEXT: {
        Simp_MsgData_DisplayTutorialText *pxData = (Simp_MsgData_DisplayTutorialText *)pxMessage->m_pData;
        Simp_Player_HUD::DisplayTutorialText(pxData->m_uTextHashID, pxData->m_uFlags);
        break;
    }
    case SIMP_MSGID_REGISTER_HOUSES_WITH_HUD:
        Simp_Player_HUD::RegisterHousesWithHUD((const Simp_MsgData_RegisterHousesWithHUD *)pxMessage->m_pData);
        break;
    case SIMP_MSGID_PLAY_DIALOGUE_EVENT: {
        Simp_MsgData_PlayDialogueEvent *pxData = (Simp_MsgData_PlayDialogueEvent *)pxMessage->m_pData;
        if ((pxData->m_uFlags & 1) == 1 && Axon_Project_System::IsEngagedInPlayerCombat())
            break;
        Simp_Dialogue_Manager::PlayDialogueEvent(pxData->m_uDialogueEventHash, pxMessage->To, false, false);
        break;
    }
    }
}
