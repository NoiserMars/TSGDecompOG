// Local player. Owns the control map its controller fills; converts it to control data each frame: menu controls
// while paused or without control, the Wii Moment game types' own controls, else the full move set. Registers its
// controller for rumble; handles player 2 drop-in.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// The file's memory-management static.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Player.h"
#include "Asura_ControlManager.h"
#include "Asura_CommandConsole.h"
#include "Asura_Render.h"
#include "Asura_Rumble_System.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_Game_Core.h"
#include "Simp_Menus.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_Settings.h"

// Local players, keyed on Guid.
template <> inline Asura_Hashed_List<Simp_Player>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_Player> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_Player>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

template <> inline void Asura_Hashed_List<Simp_Player>::AddToList(Simp_Player *object)
{
    unsigned int index = object->Guid & (m_uHashSize - 1);
    Asura_Hashed_Node<Simp_Player> *node = new Asura_Hashed_Node<Simp_Player>;
    node->m_pxObject = object;
    node->m_pxNext = m_ppxHeadOfList[index];
    node->m_bDeleted = false;
    m_ppxHeadOfList[index] = node;
}

template <> inline void Asura_Hashed_List<Simp_Player>::RemoveFromList(Simp_Player *object)
{
    unsigned int index = object->Guid & (m_uHashSize - 1);
    Asura_Hashed_Node<Simp_Player> *previous = 0;
    for (Asura_Hashed_Node<Simp_Player> *node = m_ppxHeadOfList[index]; node;
         previous = node, node = node->m_pxNext) {
        if (node->m_pxObject == object) {
            if (m_uNumIterationsInProgress) {
                node->m_bDeleted = true;
            } else {
                if (previous)
                    previous->m_pxNext = node->m_pxNext;
                else
                    m_ppxHeadOfList[index] = node->m_pxNext;
                delete node;
            }
            return;
        }
    }
}

// Every local player (two buckets).
Asura_Hashed_List<Simp_Player> Simp_Player::s_xList(1);

// A new player has no local index yet (-1) and creates its 90 control mappings.
Simp_Player::Simp_Player(unsigned int uForcedGUID)
    : Asura_Entity_Player(uForcedGUID, false), m_sLocalPlayerIdx(-1), m_bInteractionButtonLatch(false)
{
    m_xControlData.Reset();
    m_xControlMap.CreateMappings(NUM_MAPPINGS);
    Asura_ControlManager::AddDefaultControls(&m_xControlMap);
    s_xList.AddToList(this);
}

Simp_Player::~Simp_Player()
{
    Asura_Rumble_System::RemovePlayer(m_sLocalPlayerIdx);
    Asura_ControlManager::RemoveDefaultControls(&m_xControlMap);
    s_xList.RemoveFromList(this);
}

void Simp_Player::Render()
{
    Platform_Render();
}

void Simp_Player::Update()
{
    UpdateControlData();
}

// Controls are blocked while the cutscene or a chat camera has the camera (unless a Wii Moment or a dancing player
// forces them on), while the players switch, and while the console is down.
static inline bool HasGameControl()
{
    if ((Asura_Render::s_bCutsceneHasCameraControl || Simp_ClientEntity_Player::GetChatCamHasCameraControl()) &&
        !((Simp_Settings::IsWiiMoment() || Simp_ClientEntity_Player::IsAnyPlayerInDDRMode()) &&
          Simp_Game_Core::IsForcingEnableControls()))
        return false;
    if (Simp_ServerEntity_Player::s_ePlayerSwitchState == 1)
        return false;
    return !Asura_CommandConsole::IsConsoleDown();
}

// Builds this frame's control data from the control map. In Bite Night, mappings 46..73 are the throws.
void Simp_Player::UpdateControlData()
{
    short sPlayer;
    float fValue;
    Asura_Vector_2 xLastFrameDir = m_xControlData.m_xDirection;

    m_xControlData.Reset();
    m_xControlData.m_bPause = IsMappingActive(MAPPING_PAUSE);
    m_xControlData.m_bObjectives = IsMappingActive(MAPPING_OBJECTIVES) && !Simp_Settings::IsWiiMoment();

    if ((Simp_Game_Core::IsPaused() || !HasGameControl()) && !Simp_Game_Core::s_bRequestInterrupt) {
        m_xControlData.m_bMenuUp = IsMappingActive(MAPPING_MENU_UP);
        m_xControlData.m_bMenuDown = IsMappingActive(MAPPING_MENU_DOWN);
        m_xControlData.m_bMenuOK = IsMappingActive(MAPPING_MENU_OK);
        Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_0_SUPERFOOD_B_RELEASED);
        Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_1_SUPERFOOD_B_RELEASED);
        Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_0_SUPERFOOD_Z_RELEASED);
        Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_1_SUPERFOOD_Z_RELEASED);
    } else {
        switch (Simp_Settings::s_eGameType) {
        case SIMP_GAMETYPE_WIIMOMENT_SUPERFOOD: {
            unsigned int uLocalPlayerIndex = m_sLocalPlayerIdx;

            if (!m_bInteractionButtonLatch && IsMappingActive(MAPPING_SUPERFOOD_INTERACTION)) {
                Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_SUPERFOOD_INTERACTION);
                m_bInteractionButtonLatch = true;
            }
            if (!IsMappingActive(MAPPING_SUPERFOOD_INTERACTION))
                m_bInteractionButtonLatch = false;

            for (unsigned int uCount = 0; uCount <= 27; uCount++) {
                if (IsMappingActive((Mapping)(uCount + 46))) {
                    SIMP_INTERACTION eInteraction;
                    switch (uCount + 46) {
                    case 46: case 47: case 48: case 49: case 50: case 51: case 52: case 53:
                    case 54: case 55: case 56: case 57: case 58: case 59: case 60: case 61:
                    case 62: case 63: case 64: case 65: case 66: case 67: case 68: case 69:
                        eInteraction = (SIMP_INTERACTION)(uLocalPlayerIndex ? uCount + 52 : uCount + 28);
                        break;
                    case 70: case 71: case 72: case 73:
                        eInteraction = (SIMP_INTERACTION)(uLocalPlayerIndex ? uCount + 59 : uCount + 55);
                        break;
                    default:
                        eInteraction = SIMP_INTERACTION_PLAYER_0_SUPERFOOD_DISCARD_RH;
                        break;
                    }
                    Simp_ServerEntity_InteractionTrigger::ClientTrigger(eInteraction);
                }
            }

            m_xControlData.m_xTargetDirection.x = m_xControlMap.GetValue(MAPPING_MOVE_HORIZONTAL);
            m_xControlData.m_xTargetDirection.y = m_xControlMap.GetValue(MAPPING_MOVE_VERTICAL);
            break;
        }
        case SIMP_GAMETYPE_WIIMOMENT_BARTWINGS:
            m_xControlData.m_xTiltDirection.x = m_xControlMap.GetValue(MAPPING_BARTWINGS_TILT_HORIZONTAL);
            m_xControlData.m_xTiltDirection.y = m_xControlMap.GetValue(MAPPING_BARTWINGS_TILT_VERTICAL);
            m_xControlData.m_bCharge = IsMappingActive(MAPPING_BARTWINGS_CHARGE);
            m_xControlData.m_fLookHorizontal = 0.0f;
            m_xControlData.m_fLookVertical = 0.0f;
            break;
        case SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING:
            m_xControlData.m_xTiltDirection.x = m_xControlMap.GetValue(MAPPING_BOWLING_TILT_HORIZONTAL);
            m_xControlData.m_xTiltDirection.x *= m_xControlData.m_xTiltDirection.x * m_xControlData.m_xTiltDirection.x;
            m_xControlData.m_xTiltDirection.y = m_xControlMap.GetValue(MAPPING_BOWLING_TILT_VERTICAL);
            m_xControlData.m_xTiltDirection.y *= m_xControlData.m_xTiltDirection.y * m_xControlData.m_xTiltDirection.y;
            m_xControlData.m_bJump = IsMappingActive(MAPPING_BOWLING_JUMP);
            m_xControlData.m_bCharge = IsMappingActive(MAPPING_BOWLING_CHARGE);
            m_xControlData.m_fLookHorizontal = 0.0f;
            m_xControlData.m_fLookVertical = 0.0f;
            break;
        default:
            m_xControlData.m_bHoBToggle = IsMappingActive(MAPPING_HOB_TOGGLE);
            m_xControlData.m_bHoBObjectPickup = IsMappingActive(MAPPING_HOB_OBJECT_PICKUP);
            m_xControlData.m_bHoBObjectDrop = IsMappingActive(MAPPING_HOB_OBJECT_DROP);
            m_xControlData.m_bHoBFlick = IsMappingActive(MAPPING_HOB_FLICK);
            m_xControlData.m_bHoBLightning = IsMappingActive(MAPPING_HOB_LIGHTNING);
            if (IsMappingActive(MAPPING_STICK_LOOK)) {
                m_xControlData.m_xHoBDirection.x = 0.0f;
                m_xControlData.m_xHoBDirection.y = 0.0f;
                m_xControlData.m_fHoBLookHorizontal = m_xControlMap.GetValue(MAPPING_HOB_DIRECTION_HORIZONTAL);
            } else {
                m_xControlData.m_xHoBDirection.x = m_xControlMap.GetValue(MAPPING_HOB_DIRECTION_HORIZONTAL);
                m_xControlData.m_xHoBDirection.y = m_xControlMap.GetValue(MAPPING_HOB_DIRECTION_VERTICAL);
                m_xControlData.m_fHoBLookHorizontal = m_xControlMap.GetValue(MAPPING_HOB_LOOK_HORIZONTAL);
            }
            m_xControlData.m_bTogglePlayer = IsMappingActive(MAPPING_TOGGLE_PLAYER);
            m_xControlData.m_bBartGlide = IsMappingActive(MAPPING_BART_GLIDE);
            m_xControlData.m_bSlingshot = IsMappingActive(MAPPING_SLINGSHOT);
            m_xControlData.m_bBartGrapple = IsMappingActive(MAPPING_BART_GRAPPLE);
            m_xControlData.m_bHomerball = IsMappingActive(MAPPING_HOMERBALL);
            m_xControlData.m_bCharge = IsMappingActive(MAPPING_CHARGE);
            m_xControlData.m_bHelium = IsMappingActive(MAPPING_HELIUM);
            m_xControlData.m_bGummi = IsMappingActive(MAPPING_GUMMI);
            m_xControlData.m_bGummiShoot = IsMappingActive(MAPPING_GUMMI_SHOOT);
            m_xControlData.m_bGummiBlast = IsMappingActive(MAPPING_GUMMI_BLAST);
            m_xControlData.m_bHeliumJump = IsMappingActive(MAPPING_HELIUM_JUMP);
            m_xControlData.m_bMob = IsMappingActive(MAPPING_MOB);
            m_xControlData.m_bMobOrder = IsMappingActive(MAPPING_MOB_ORDER);
            m_xControlData.m_bSaxStun = IsMappingActive(MAPPING_SAX_STUN);
            m_xControlData.m_bJump = IsMappingActive(MAPPING_JUMP);
            m_xControlData.m_bPunch = IsMappingActive(MAPPING_PUNCH);
            m_xControlData.m_bPunch3 = IsMappingActive(MAPPING_PUNCH3);
            m_xControlData.m_bRadialAttack = IsMappingActive(MAPPING_RADIAL_ATTACK);
            m_xControlData.m_bGoBerserk = IsMappingActive(MAPPING_GO_BERSERK);
            m_xControlData.m_bRadialCharge = IsMappingActive(MAPPING_RADIAL_CHARGE);
            m_xControlData.m_bUse = IsMappingActive(MAPPING_USE);
            m_xControlData.m_bMaggieUse = IsMappingActive(MAPPING_MAGGIE_USE);
            if (IsMappingActive(MAPPING_STICK_LOOK)) {
                sPlayer = m_sLocalPlayerIdx;
                fValue = m_xControlMap.GetValue(MAPPING_MOVE_HORIZONTAL);
                m_xControlData.m_fLookHorizontal = fValue * Simp_Menus::GetCameraHorzMultiplier(sPlayer + 1);
                sPlayer = m_sLocalPlayerIdx;
                fValue = m_xControlMap.GetValue(MAPPING_MOVE_VERTICAL);
                m_xControlData.m_fLookVertical = fValue * Simp_Menus::GetCameraVertMultiplier(sPlayer + 1);
            } else {
                sPlayer = m_sLocalPlayerIdx;
                fValue = m_xControlMap.GetValue(MAPPING_LOOK_HORIZONTAL);
                m_xControlData.m_fLookHorizontal = fValue * Simp_Menus::GetCameraHorzMultiplier(sPlayer + 1);
                sPlayer = m_sLocalPlayerIdx;
                fValue = m_xControlMap.GetValue(MAPPING_LOOK_VERTICAL);
                m_xControlData.m_fLookVertical = fValue * Simp_Menus::GetCameraVertMultiplier(sPlayer + 1);
            }
            m_xControlData.m_bResetCamera = IsMappingActive(MAPPING_RESET_CAMERA);
            m_xControlData.m_bTarget = IsMappingActive(MAPPING_TARGET);
            if (IsMappingActive(MAPPING_STICK_LOOK)) {
                m_xControlData.m_xTargetDirection.x = 0.0f;
                m_xControlData.m_xTargetDirection.y = 0.0f;
            } else {
                m_xControlData.m_xTargetDirection.x = m_xControlMap.GetValue(MAPPING_MOVE_HORIZONTAL);
                m_xControlData.m_xTargetDirection.y = m_xControlMap.GetValue(MAPPING_MOVE_VERTICAL);
            }
            m_xControlData.m_xDirection = m_xControlData.m_xTargetDirection;
            m_xControlData.m_xDirectionLastFrame = xLastFrameDir;
            m_xControlData.m_xTiltDirection.x = m_xControlMap.GetValue(MAPPING_TILT_HORIZONTAL);
            m_xControlData.m_xTiltDirection.y = m_xControlMap.GetValue(MAPPING_TILT_VERTICAL);
            m_xControlData.m_bHUDGoBack = IsMappingActive(MAPPING_HUD_GO_BACK);
            m_xControlData.m_bDPadUp = IsMappingActive(MAPPING_DPAD_UP);
            m_xControlData.m_bDPadDown = IsMappingActive(MAPPING_DPAD_DOWN);
            m_xControlData.m_bDPadLeft = IsMappingActive(MAPPING_DPAD_LEFT);
            m_xControlData.m_bDPadRight = IsMappingActive(MAPPING_DPAD_RIGHT);
            break;
        }
    }

    Platform_UpdateControlData();

    if (m_sLocalPlayerIdx == 0 && !FindEntity(1001)) {
        if (IsMappingActive(MAPPING_DROP_IN))
            Simp_Game_Core::RequestDropIn();
    }
}

#pragma push
#pragma opt_propagation off
// Sets the player's local index and registers its controller for rumble.
void Simp_Player::SetLocalPlayerIndex(unsigned int uIndex)
{
    int iPlayer = uIndex;
    m_sLocalPlayerIdx = uIndex;
    Asura_Rumble_System::AddPlayer(iPlayer, Guid);
    Platform_InitialiseDefaultMappings();
}
#pragma pop

unsigned int Simp_Player::GetLocalPlayerIndex() const
{
    return m_sLocalPlayerIdx;
}
