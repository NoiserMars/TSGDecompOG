#ifndef ASURA_TELEPORT_SYSTEM_H
#define ASURA_TELEPORT_SYSTEM_H

#include "Asura_StreamValueViews.h"   // Asura_Vector_3, Asura_Quat

class Asura_Message;
class Asura_Message_BeginPlayerTeleport;
// Where one teleported player goes: player, destination position, orientation.
class Asura_TeleportedPlayerData {
public:
    unsigned int m_uPlayerGuid;                 // 0x00
    Asura_Vector_3 m_xPosition;                 // 0x04
    Asura_Quat m_xOrientation;                  // 0x10
};
typedef char AsuraTeleportedPlayerDataSize[sizeof(Asura_TeleportedPlayerData) == 32 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Teleports players and entities. Player teleport: fade out, move the players, fade back in. The game can
//          supply its own server-entity teleport.
//-----------------------------------------------------------------------------
class Asura_Teleport_System {
public:
    enum State { UNUSED, FADE_OUT, TELEPORTING, FADE_IN, MAX_STATES };

private:
    static void BeginPlayerTeleport(const Asura_Message_BeginPlayerTeleport *pxData);
    static void TeleportServerEntity(const unsigned int uGuidToTeleport, const Asura_Vector_3 &xPosition,
                                     const Asura_Quat &xOrientation);
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void TeleportEntity(const unsigned int uGuidToTeleport, const unsigned int uDestinationGuid);
    static bool HandleClientMessages(const Asura_Message *pxMessage);

private:
    static State s_eCurrentState;
    static State s_eNewState;
    static unsigned int s_uCurrentFadeColour;
    static float s_fTimeInState;
    static float s_fFadeInDuration;
    static float s_fFadeOutDuration;
    static unsigned int s_uTargetFadeColour;
    static Asura_TeleportedPlayerData s_axTeleportedPlayerData[1];
public:
    // Game's own server-entity teleport, if any.
    static bool (*s_pfnProjectTeleportServerEntity)(unsigned int uGuidToTeleport, const Asura_Vector_3 &xPosition,
                                                    const Asura_Quat &xOrientation);
};

#endif
