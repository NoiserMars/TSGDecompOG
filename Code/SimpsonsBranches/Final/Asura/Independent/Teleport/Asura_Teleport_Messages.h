#ifndef ASURA_TELEPORT_MESSAGES_H
#define ASURA_TELEPORT_MESSAGES_H

// Teleport messages.
#include "Asura_StreamValueViews.h"   // Asura_Vector_3, Asura_Quat
// Starts a player teleport. Which players go (one bit each), destination and facing, and the fade out / fade in
// around it (zero colour = no fade).
class Asura_Message_BeginPlayerTeleport {
public:
    unsigned int m_uPlayerMask;                 // 0x00
    Asura_Vector_3 m_xPosition;                 // 0x04
    Asura_Quat m_xOrientation;                  // 0x10
    float m_fFadeInDuration;                    // 0x20
    float m_fFadeOutDuration;                   // 0x24
    unsigned int m_uFadeColour;                 // 0x28
};
typedef char AsuraMessageBeginPlayerTeleportSize[sizeof(Asura_Message_BeginPlayerTeleport) == 44 ? 1 : -1];

// Teleport message payload: new position and orientation.
class Asura_Message_Teleport {
public:
    void SetPosition(const Asura_Vector_3 &xPosition) { m_xPosition = xPosition; }
    void SetOrientation(const Asura_Matrix_3x3 &xOrientation) { m_xOrientation.FromMatrix(xOrientation); }
    void GetPosition(Asura_Vector_3 &xPosition) const { xPosition = m_xPosition; }
    void GetOrientation(Asura_Matrix_3x3 &xOrientation) const { m_xOrientation.ToMatrix(xOrientation); }
    Asura_Vector_3 m_xPosition;                 // 0x00
    Asura_Quat m_xOrientation;                  // 0x0C
};
typedef char AsuraMessageTeleportSize[sizeof(Asura_Message_Teleport) == 28 ? 1 : -1];

#endif
