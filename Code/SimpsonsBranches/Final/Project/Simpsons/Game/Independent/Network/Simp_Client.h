#ifndef SIMP_CLIENT_H
#define SIMP_CLIENT_H

// Game client message handler, called by the network system for each message the client receives. Plus the
// payloads of the messages it reads.
#include "Simp_Rumble_System.h"   // SimpRumbleEffect

class Asura_Message;

// Start-camera-shake payload. Sent by level data. Shakes the camera and can also play a controller rumble.
class Simp_MsgData_StartCameraShake {
public:
    float m_fAmplitude;                   // 0x00
    float m_fFrequency;                   // 0x04
    float m_fDuration;                    // 0x08
    float m_fMaxDist;                     // 0x0C
    unsigned int m_uSourceGuid;           // 0x10
    SimpRumbleEffect m_eRumbleEffect;     // 0x14 rumble to play. The table size means no rumble
};

// Set-up-HUD-trigger payload.
class Simp_MsgData_SetupHUDTrigger {
public:
    unsigned int m_uTriggerGUID;          // 0x00
    int m_iWidgetStyle;                   // 0x04
};

// Display-tutorial-text payload.
class Simp_MsgData_DisplayTutorialText {
public:
    unsigned int m_uTextHashID;           // 0x00
    unsigned int m_uFlags;                // 0x04
};

// Play-dialogue-event payload. Sent when an actor should speak a dialogue event.
class Simp_MsgData_PlayDialogueEvent {
public:
    unsigned int m_uDialogueEventHash;    // 0x00 dialogue event to play
    bool m_bInterrupt;                    // 0x04
    unsigned int m_uFlags;                // 0x08 tested as masks 1 and 2
};

// Layout checks
#define SIMP_CLIENT_MSGDATA_OFFSET(type, member, offset) \
    typedef char type##_##member##_offset[(unsigned)&((type *)0)->member == offset ? 1 : -1]
SIMP_CLIENT_MSGDATA_OFFSET(Simp_MsgData_StartCameraShake, m_uSourceGuid, 16);
SIMP_CLIENT_MSGDATA_OFFSET(Simp_MsgData_StartCameraShake, m_eRumbleEffect, 20);
SIMP_CLIENT_MSGDATA_OFFSET(Simp_MsgData_SetupHUDTrigger, m_iWidgetStyle, 4);
SIMP_CLIENT_MSGDATA_OFFSET(Simp_MsgData_DisplayTutorialText, m_uFlags, 4);
SIMP_CLIENT_MSGDATA_OFFSET(Simp_MsgData_PlayDialogueEvent, m_bInterrupt, 4);
SIMP_CLIENT_MSGDATA_OFFSET(Simp_MsgData_PlayDialogueEvent, m_uFlags, 8);
#undef SIMP_CLIENT_MSGDATA_OFFSET
typedef char SimpMsgDataPlayDialogueEventSize[sizeof(Simp_MsgData_PlayDialogueEvent) == 12 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Game client. Handles the game-specific messages the client receives.
//-----------------------------------------------------------------------------
class Simp_Client {
public:
    static void MessageHandler(const Asura_Message *pxMessage);
};

#endif
