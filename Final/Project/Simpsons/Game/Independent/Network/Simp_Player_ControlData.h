#ifndef SIMP_PLAYER_CONTROLDATA_H
#define SIMP_PLAYER_CONTROLDATA_H
#include "Asura_StreamValueViews.h"
// One frame of a player's controls. Look and movement directions, tilt and Hand of Buddha directions, and the
// control flag words.
class Simp_Player_ControlData {
public:
    // Clears every direction, look value and control flag.
    void Reset()
    {
        m_fLookVertical = 0.0f;
        m_fLookHorizontal = 0.0f;
        m_xTargetDirection.Zero();
        m_xDirection.Zero();
        m_xDirectionLastFrame.Zero();
        m_xTiltDirection.Zero();
        m_xHoBDirection.Zero();
        m_fHoBLookHorizontal = 0.0f;
        m_uControlFlags = 0;
        m_uExtraControlFlags = 0;
    }

    float m_fLookVertical, m_fLookHorizontal;                           // 0x00
    Asura_Vector_2 m_xTargetDirection, m_xDirection, m_xDirectionLastFrame;   // 0x08
    Asura_Vector_2 m_xTiltDirection, m_xHoBDirection;                   // 0x20
    float m_fHoBLookHorizontal;                                         // 0x30
    // Control bits, first field in the most significant bit.
    union {
        unsigned int m_uControlFlags;                                   // 0x34
        struct {
            unsigned int m_bJump : 1;
            unsigned int m_bHeliumJump : 1;
            unsigned int m_bPunch : 1;
            unsigned int m_bPunch3 : 1;
            unsigned int m_bRadialAttack : 1;
            unsigned int m_bUse : 1;
            unsigned int m_bMaggieUse : 1;
            unsigned int m_bTogglePlayer : 1;
            unsigned int m_bHomerball : 1;
            unsigned int m_bHelium : 1;
            unsigned int m_bGummi : 1;
            unsigned int m_bCharge : 1;
            unsigned int m_bGummiShoot : 1;
            unsigned int m_bGummiBlast : 1;
            unsigned int m_bBartGlide : 1;
            unsigned int m_bTarget : 1;
            unsigned int m_bSlingshot : 1;
            unsigned int m_bMob : 1;
            unsigned int m_bMobOrder : 1;
            unsigned int m_bHoBToggle : 1;
            unsigned int m_bHoBObjectPickup : 1;
            unsigned int m_bHoBObjectDrop : 1;
            unsigned int m_bMenuUp : 1;
            unsigned int m_bMenuDown : 1;
            unsigned int m_bMenuOK : 1;
            unsigned int m_bBartGrapple : 1;
            unsigned int m_bPause : 1;
            unsigned int m_bSaxStun : 1;
            unsigned int m_bHoBFlick : 1;
            unsigned int m_bHoBLightning : 1;
            unsigned int m_bGoBerserk : 1;
            unsigned int m_bHUDGoBack : 1;
        };
    };
    union {
        unsigned int m_uExtraControlFlags;                              // 0x38
        struct {
            unsigned int m_bObjectives : 1;
            unsigned int m_bResetCamera : 1;
            unsigned int m_bRadialCharge : 1;
            unsigned int m_bDPadUp : 1;
            unsigned int m_bDPadDown : 1;
            unsigned int m_bDPadLeft : 1;
            unsigned int m_bDPadRight : 1;
            unsigned int m_uSpare : 25;
        };
    };
};
typedef char PlayerControlDataSize[sizeof(Simp_Player_ControlData) == 60 ? 1 : -1];
#endif
