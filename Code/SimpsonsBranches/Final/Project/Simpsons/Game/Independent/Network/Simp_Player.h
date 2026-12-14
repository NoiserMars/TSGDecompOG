#ifndef SIMP_PLAYER_H
#define SIMP_PLAYER_H

#include "Asura_Entity_Player.h"
#include "Asura_ControlMap.h"
#include "Simp_Player_ControlData.h"
#include "Asura_HashedList.h"

//-----------------------------------------------------------------------------
// Purpose: A player of the game, separate from the character they control. Control map + the control data
// read from it each frame. Every player kept in a list.
//-----------------------------------------------------------------------------
class Simp_Player : public Asura_Entity_Player {
public:
    // Control mappings: 22 skips a cutscene, and the pause sequence tests 23.
    // Each mapping is named after the control it drives. 46..73 are Bite Night's gestures; 19 and 83 are bound but
    // never read.
    enum Mapping {
        MAPPING_MOVE_VERTICAL = 0, MAPPING_MOVE_HORIZONTAL = 1, MAPPING_TILT_VERTICAL = 3,
        MAPPING_TILT_HORIZONTAL = 4, MAPPING_LOOK_HORIZONTAL = 5, MAPPING_LOOK_VERTICAL = 6, MAPPING_TARGET = 7,
        MAPPING_STICK_LOOK = 8, MAPPING_RESET_CAMERA = 9, MAPPING_USE = 10, MAPPING_SLINGSHOT = 11,
        MAPPING_JUMP = 12, MAPPING_PUNCH = 13, MAPPING_PUNCH3 = 14, MAPPING_RADIAL_ATTACK = 15,
        MAPPING_GO_BERSERK = 16, MAPPING_TOGGLE_PLAYER = 17, MAPPING_PAUSE = 18, MAPPING_MENU_UP = 20,
        MAPPING_MENU_DOWN = 21, MAPPING_MENU_OK = 22, MAPPING_DROP_IN = 23, MAPPING_BART_GLIDE = 24,
        MAPPING_BART_GRAPPLE = 25, MAPPING_HOMERBALL = 26, MAPPING_CHARGE = 27, MAPPING_HELIUM = 28,
        MAPPING_HELIUM_JUMP = 29, MAPPING_GUMMI = 30, MAPPING_GUMMI_SHOOT = 31, MAPPING_GUMMI_BLAST = 32,
        MAPPING_HOB_TOGGLE = 33, MAPPING_HOB_DIRECTION_VERTICAL = 34, MAPPING_HOB_DIRECTION_HORIZONTAL = 35,
        MAPPING_HOB_LOOK_HORIZONTAL = 36, MAPPING_HOB_OBJECT_PICKUP = 37, MAPPING_HOB_OBJECT_DROP = 38,
        MAPPING_HOB_FLICK = 40, MAPPING_HOB_LIGHTNING = 41, MAPPING_SAX_STUN = 42, MAPPING_MOB = 43,
        MAPPING_MOB_ORDER = 44, MAPPING_MAGGIE_USE = 45, MAPPING_SUPERFOOD_INTERACTION = 74,
        MAPPING_BARTWINGS_TILT_VERTICAL = 75, MAPPING_BARTWINGS_TILT_HORIZONTAL = 76, MAPPING_BARTWINGS_CHARGE = 77,
        MAPPING_BOWLING_TILT_VERTICAL = 78, MAPPING_BOWLING_TILT_HORIZONTAL = 79, MAPPING_BOWLING_CHARGE = 80,
        MAPPING_BOWLING_JUMP = 81, MAPPING_HUD_GO_BACK = 82, MAPPING_OBJECTIVES = 84, MAPPING_RADIAL_CHARGE = 85,
        MAPPING_DPAD_UP = 86, MAPPING_DPAD_DOWN = 87, MAPPING_DPAD_LEFT = 88, MAPPING_DPAD_RIGHT = 89,
        NUM_MAPPINGS = 90
    };
    Simp_Player(unsigned int uForcedGUID);
    virtual ~Simp_Player();
    virtual void Render();
    virtual void SetCamera() {}
    virtual void MakeCommandMessageForServer() {}
    virtual void Update();
    void UpdateControlData();
    void Platform_UpdateControlData();
    void Platform_Render();
    void Platform_InitialiseDefaultMappings();
    void SetLocalPlayerIndex(unsigned int uIndex);
    unsigned int GetLocalPlayerIndex() const;
    bool IsMappingActive(Mapping eMapping) const { return m_xControlMap.GetValue(eMapping) != 0.0f; }
    const Simp_Player_ControlData *GetControlData() const { return &m_xControlData; }
    static Asura_Hashed_List<Simp_Player> *GetList() { return &s_xList; }
    // Finds a player by entity GUID.
    static Simp_Player *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
    static Asura_Hashed_List<Simp_Player> s_xList;

    Asura_ControlMap m_xControlMap;                  // 0x08
    short m_sLocalPlayerIdx;                         // 0x24 the player's local index
    Simp_Player_ControlData m_xControlData;          // 0x28 this frame's controls
    // Set when control 74 is pressed (fires the interaction trigger once), cleared on release.
    bool m_bInteractionButtonLatch;                  // 0x64
};

// Layout checks
typedef char SimpPlayerAllocatedSize[sizeof(Simp_Player) == 120 ? 1 : -1];
typedef char SimpPlayerLocalIndexOffset[(unsigned)&((Simp_Player *)0)->m_sLocalPlayerIdx == 36 ? 1 : -1];
typedef char SimpPlayerControlDataOffset[(unsigned)&((Simp_Player *)0)->m_xControlData == 40 ? 1 : -1];
typedef char SimpPlayerByte100Offset[(unsigned)&((Simp_Player *)0)->m_bInteractionButtonLatch == 100 ? 1 : -1];

#endif
