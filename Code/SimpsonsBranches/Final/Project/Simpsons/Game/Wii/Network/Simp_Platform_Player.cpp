// Wii half of the TSG player. Control update (two console switches for experimental controls, plus the
// player-2 drop-in request), the release-empty debug render and the default control mappings.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_Player.h"
#include "Simp_Game_Core.h"
#include "Asura_Input.h"
#include "Asura_CommandConsole.h"
#include "Asura_ControlMap.h"
#include "Asura_Wii_Input.h"
#include "Asura_Vector_3.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Toggle experiment. InitialiseDefaultMappings registers the switch, UpdateControlData remaps mapping 17 when it
// changes.
static bool dbg_bUseToggle;
static bool g_bWasUsingToggle;
// Gummi Homer blast experiment, handled the same way.
static bool dbg_bUseGummiBlast;
static bool g_bWasUsingGummiBlast;

// Applies the experimental control switches and lets player 2 drop in.
void Simp_Player::Platform_UpdateControlData()
{
    // Toggle switch: mapping 17 uses key 29 when on, the default key 2 when off.
    if (g_bWasUsingToggle != dbg_bUseToggle) {
        g_bWasUsingToggle = dbg_bUseToggle;
        m_xControlMap.DeleteMapping(MAPPING_TOGGLE_PLAYER);
        m_xControlMap.AddKeyMapping(MAPPING_TOGGLE_PLAYER, dbg_bUseToggle ? ASURA_WII_KEY_BOTH_SHAKE : ASURA_WII_KEY_C, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    }
    // Gummi Homer blast switch: mapping 32 uses key 0 when on, the default key 27 when off.
    if (g_bWasUsingGummiBlast != dbg_bUseGummiBlast) {
        g_bWasUsingGummiBlast = dbg_bUseGummiBlast;
        m_xControlMap.DeleteMapping(MAPPING_GUMMI_BLAST);
        m_xControlMap.AddKeyMapping(MAPPING_GUMMI_BLAST, dbg_bUseGummiBlast ? ASURA_WII_KEY_A : ASURA_WII_KEY_REMOTE_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    }
    // Player 2 drops in from controller 1 (key 11) while local player 0 updates and no player 1001 exists.
    if (Asura_Input::GetKeyValue(1, 11) > 0.0f && m_sLocalPlayerIdx == 0 && !FindEntity(1001))
        Simp_Game_Core::RequestDropIn();
}

// Debug render origin. Nothing reads it in the release build.
static Asura_Vector_3 dbg_xOrigin(0.0f, -3.0f, 0.0f);

// DOES_NOTHING: the debug render is compiled out.
void Simp_Player::Platform_Render()
{
}

// Registers the switches and builds the default control mappings.
void Simp_Player::Platform_InitialiseDefaultMappings()
{
    dbg_bUseToggle = false;
    Asura_CommandConsole::AddVar(L"WiiControls.Experimental.UseToggle", &dbg_bUseToggle,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"WiiControls.Experimental.UseGummiBlast", &dbg_bUseGummiBlast,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);

    m_xControlMap.m_uControllerIndex = m_sLocalPlayerIdx;

    m_xControlMap.AddHoldKeyMapping(MAPPING_LOOK_HORIZONTAL, ASURA_WII_KEY_LEFT, 0.0f, -1.0f, Asura_ControlMapping_HoldKey::NO_RAMPING, Asura_ControlMapping::ON_PRESS);
    m_xControlMap.AddHoldKeyMapping(MAPPING_LOOK_HORIZONTAL, ASURA_WII_KEY_RIGHT, 0.0f, 1.0f, Asura_ControlMapping_HoldKey::NO_RAMPING, Asura_ControlMapping::ON_PRESS);
    m_xControlMap.AddHoldKeyMapping(MAPPING_LOOK_VERTICAL, ASURA_WII_KEY_UP, 0.0f, 1.0f, Asura_ControlMapping_HoldKey::NO_RAMPING, Asura_ControlMapping::ON_PRESS);
    m_xControlMap.AddHoldKeyMapping(MAPPING_LOOK_VERTICAL, ASURA_WII_KEY_DOWN, 0.0f, -1.0f, Asura_ControlMapping_HoldKey::NO_RAMPING, Asura_ControlMapping::ON_PRESS);

    m_xControlMap.AddAxisMapping(MAPPING_MOVE_HORIZONTAL, ASURA_WII_KEY_STICK_RIGHT, ASURA_WII_KEY_STICK_LEFT, 1.0f, 0.0f, -1.0f, ASURA_CONTROLMAPPING_AXIS_MASK_ALL);
    m_xControlMap.AddAxisMapping(MAPPING_MOVE_VERTICAL, ASURA_WII_KEY_STICK_UP, ASURA_WII_KEY_STICK_DOWN, 1.0f, 0.0f, -1.0f, ASURA_CONTROLMAPPING_AXIS_MASK_ALL);
    m_xControlMap.AddAxisMapping(MAPPING_TILT_VERTICAL, ASURA_WII_KEY_NUNCHUK_TILT_UP_DOWN_POS, ASURA_WII_KEY_NUNCHUK_TILT_UP_DOWN_NEG, 1.0f, 0.0f, -1.0f, ASURA_CONTROLMAPPING_AXIS_MASK_ALL);
    m_xControlMap.AddAxisMapping(MAPPING_TILT_HORIZONTAL, ASURA_WII_KEY_NUNCHUK_TILT_LEFT_RIGHT_POS, ASURA_WII_KEY_NUNCHUK_TILT_LEFT_RIGHT_NEG, 1.0f, 0.0f, -1.0f, ASURA_CONTROLMAPPING_AXIS_MASK_ALL);

    m_xControlMap.AddKeyMapping(MAPPING_USE, ASURA_WII_KEY_A, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_JUMP, ASURA_WII_KEY_A, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_PUNCH, ASURA_WII_KEY_B, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_PUNCH3, ASURA_WII_KEY_B, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_RADIAL_ATTACK, ASURA_WII_KEY_BOTH_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddHoldKeyMapping(MAPPING_TARGET, ASURA_WII_KEY_Z, 0.25f, 1.0f, Asura_ControlMapping_HoldKey::NO_RAMPING, Asura_ControlMapping::ON_PRESS);
    m_xControlMap.AddTapKeyMapping(MAPPING_RESET_CAMERA, ASURA_WII_KEY_Z, 0.25f, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_TOGGLE_PLAYER, ASURA_WII_KEY_C, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);

    m_xControlMap.AddHoldKeyMapping(MAPPING_BART_GLIDE, ASURA_WII_KEY_A, 0.1f, 1.0f, Asura_ControlMapping_HoldKey::NO_RAMPING, Asura_ControlMapping::ON_PRESS);
    m_xControlMap.AddKeyMapping(MAPPING_SLINGSHOT, ASURA_WII_KEY_B, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_BART_GRAPPLE, ASURA_WII_KEY_REMOTE_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);

    m_xControlMap.AddKeyMapping(MAPPING_HOMERBALL, ASURA_WII_KEY_MINUS, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_CHARGE, ASURA_WII_KEY_REMOTE_FLICK, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_HELIUM, ASURA_WII_KEY_PLUS, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_HELIUM, ASURA_WII_KEY_MINUS, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_HELIUM_JUMP, ASURA_WII_KEY_A, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_GUMMI, ASURA_WII_KEY_PLUS, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_GUMMI_SHOOT, ASURA_WII_KEY_B, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_GUMMI_BLAST, ASURA_WII_KEY_REMOTE_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);

    m_xControlMap.AddKeyMapping(MAPPING_SAX_STUN, ASURA_WII_KEY_REMOTE_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_HOB_TOGGLE, ASURA_WII_KEY_A, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddAxisMapping(MAPPING_HOB_DIRECTION_HORIZONTAL, ASURA_WII_KEY_STICK_RIGHT, ASURA_WII_KEY_STICK_LEFT, 1.0f, 0.0f, -1.0f, ASURA_CONTROLMAPPING_AXIS_MASK_ALL);
    m_xControlMap.AddAxisMapping(MAPPING_HOB_DIRECTION_VERTICAL, ASURA_WII_KEY_STICK_UP, ASURA_WII_KEY_STICK_DOWN, 1.0f, 0.0f, -1.0f, ASURA_CONTROLMAPPING_AXIS_MASK_ALL);
    m_xControlMap.AddHoldKeyMapping(MAPPING_HOB_LOOK_HORIZONTAL, ASURA_WII_KEY_LEFT, 0.0f, -1.0f, Asura_ControlMapping_HoldKey::NO_RAMPING, Asura_ControlMapping::ON_PRESS);
    m_xControlMap.AddHoldKeyMapping(MAPPING_HOB_LOOK_HORIZONTAL, ASURA_WII_KEY_RIGHT, 0.0f, 1.0f, Asura_ControlMapping_HoldKey::NO_RAMPING, Asura_ControlMapping::ON_PRESS);
    m_xControlMap.AddKeyMapping(MAPPING_HOB_OBJECT_PICKUP, ASURA_WII_KEY_B, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_HOB_OBJECT_DROP, ASURA_WII_KEY_B, Asura_ControlMapping::ON_RELEASE, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_HOB_FLICK, ASURA_WII_KEY_REMOTE_FLICK, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_HOB_LIGHTNING, ASURA_WII_KEY_REMOTE_FLICK, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);

    m_xControlMap.AddKeyMapping(MAPPING_MAGGIE_USE, ASURA_WII_KEY_A, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);

    m_xControlMap.AddKeyMapping(MAPPING_MOB, ASURA_WII_KEY_REMOTE_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_MOB_ORDER, ASURA_WII_KEY_REMOTE_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);

    m_xControlMap.AddKeyMapping(MAPPING_PAUSE, ASURA_WII_KEY_TWO, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(19, ASURA_WII_KEY_ONE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddHoldKeyMapping(83, ASURA_WII_KEY_ONE, 0.5f, 1.0f, Asura_ControlMapping_HoldKey::NO_RAMPING, Asura_ControlMapping::ON_PRESS);
    m_xControlMap.AddTapKeyMapping(MAPPING_OBJECTIVES, ASURA_WII_KEY_ONE, 0.5f, 1.0f);

    m_xControlMap.AddKeyMapping(MAPPING_MENU_UP, ASURA_WII_KEY_UP, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_MENU_DOWN, ASURA_WII_KEY_DOWN, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_MENU_OK, ASURA_WII_KEY_A, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);

    m_xControlMap.AddKeyMapping(MAPPING_HUD_GO_BACK, ASURA_WII_KEY_B, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(72, ASURA_WII_KEY_Z, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(73, ASURA_WII_KEY_Z, Asura_ControlMapping::ON_DEBOUNCED_RELEASE, 1.0f);
    m_xControlMap.AddKeyMapping(70, ASURA_WII_KEY_B, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(71, ASURA_WII_KEY_B, Asura_ControlMapping::ON_DEBOUNCED_RELEASE, 1.0f);

    m_xControlMap.AddKeyMapping(46, ASURA_WII_KEY_REMOTE_FLICK_X_NEG, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(47, ASURA_WII_KEY_REMOTE_SWING_UP_DOWN, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);

    // The two key combos (mappings 48 and 74). Each builds its two keys first, then the combo with scale 1.
    {
        Asura_ControlMapping *pxFirstMapping = new Asura_ControlMapping_Key(ASURA_WII_KEY_B, Asura_ControlMapping::ON_RELEASE, 1.0f);
        Asura_ControlMapping *pxSecondMapping =
            new Asura_ControlMapping_Key(ASURA_WII_KEY_REMOTE_FLICK_Y_POS, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
        m_xControlMap.AddCombinationMapping(48,
                                            new Asura_ControlMapping_Combination(pxFirstMapping, pxSecondMapping, 1.0f));
    }
    {
        Asura_ControlMapping *pxFirstMapping = new Asura_ControlMapping_Key(ASURA_WII_KEY_A, Asura_ControlMapping::ON_PRESS, 1.0f);
        Asura_ControlMapping *pxSecondMapping = new Asura_ControlMapping_Key(ASURA_WII_KEY_B, Asura_ControlMapping::ON_PRESS, 1.0f);
        m_xControlMap.AddCombinationMapping(MAPPING_SUPERFOOD_INTERACTION,
                                            new Asura_ControlMapping_Combination(pxFirstMapping, pxSecondMapping, 1.0f));
    }

    m_xControlMap.AddKeyMapping(49, ASURA_WII_KEY_REMOTE_FLICK_Y_POS, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(50, ASURA_WII_KEY_REMOTE_SWING_LEFT_RIGHT, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(51, ASURA_WII_KEY_REMOTE_THRUST, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(52, ASURA_WII_KEY_REMOTE_CIRCLE_CLOCKWISE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(52, ASURA_WII_KEY_REMOTE_CIRCLE_ANTICLOCKWISE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(53, ASURA_WII_KEY_REMOTE_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(54, ASURA_WII_KEY_REMOTE_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(55, ASURA_WII_KEY_REMOTE_SWING_LEFT_RIGHT, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(56, ASURA_WII_KEY_A, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(57, ASURA_WII_KEY_REMOTE_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);

    m_xControlMap.AddKeyMapping(58, ASURA_WII_KEY_NUNCHUK_FLICK_X_POS, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(59, ASURA_WII_KEY_NUNCHUK_SWING_UP_DOWN, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(60, ASURA_WII_KEY_NUNCHUK_FLICK_Y_POS, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(61, ASURA_WII_KEY_NUNCHUK_FLICK_Y_POS, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(62, ASURA_WII_KEY_NUNCHUK_SWING_LEFT_RIGHT, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(63, ASURA_WII_KEY_NUNCHUK_THRUST, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(64, ASURA_WII_KEY_NUNCHUK_CIRCLE_CLOCKWISE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(64, ASURA_WII_KEY_NUNCHUK_CIRCLE_ANTICLOCKWISE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(65, ASURA_WII_KEY_NUNCHUK_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(66, ASURA_WII_KEY_NUNCHUK_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(67, ASURA_WII_KEY_NUNCHUK_SWING_LEFT_RIGHT, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(68, ASURA_WII_KEY_C, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(69, ASURA_WII_KEY_NUNCHUK_SHAKE, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);

    m_xControlMap.AddAxisMapping(MAPPING_BARTWINGS_TILT_VERTICAL, ASURA_WII_KEY_REMOTE_TILT_UP_DOWN_POS, ASURA_WII_KEY_REMOTE_TILT_UP_DOWN_NEG, 1.0f, 0.0f, -1.0f, ASURA_CONTROLMAPPING_AXIS_MASK_ALL);
    m_xControlMap.AddAxisMapping(MAPPING_BARTWINGS_TILT_HORIZONTAL, ASURA_WII_KEY_REMOTE_TILT_LEFT_RIGHT_POS, ASURA_WII_KEY_REMOTE_TILT_LEFT_RIGHT_NEG, 1.0f, 0.0f, -1.0f, ASURA_CONTROLMAPPING_AXIS_MASK_ALL);
    m_xControlMap.AddKeyMapping(MAPPING_BARTWINGS_CHARGE, ASURA_WII_KEY_NUNCHUK_FLICK, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddAxisMapping(MAPPING_BOWLING_TILT_VERTICAL, ASURA_WII_KEY_REMOTE_TILT_LEFT_RIGHT_POS, ASURA_WII_KEY_REMOTE_TILT_LEFT_RIGHT_NEG, 1.0f, 0.0f, -1.0f, ASURA_CONTROLMAPPING_AXIS_MASK_ALL);
    m_xControlMap.AddAxisMapping(MAPPING_BOWLING_TILT_HORIZONTAL, ASURA_WII_KEY_REMOTE_TILT_UP_DOWN_NEG, ASURA_WII_KEY_REMOTE_TILT_UP_DOWN_POS, 1.0f, 0.0f, -1.0f, ASURA_CONTROLMAPPING_AXIS_MASK_ALL);
    m_xControlMap.AddKeyMapping(MAPPING_BOWLING_CHARGE, ASURA_WII_KEY_A, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_BOWLING_JUMP, ASURA_WII_KEY_REMOTE_FLICK, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);

    m_xControlMap.AddKeyMapping(MAPPING_DPAD_UP, ASURA_WII_KEY_UP, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_DPAD_DOWN, ASURA_WII_KEY_DOWN, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_DPAD_LEFT, ASURA_WII_KEY_LEFT, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
    m_xControlMap.AddKeyMapping(MAPPING_DPAD_RIGHT, ASURA_WII_KEY_RIGHT, Asura_ControlMapping::ON_DEBOUNCED_PRESS, 1.0f);
}
