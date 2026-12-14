#ifndef SIMP_HOMER_MESSAGE_H
#define SIMP_HOMER_MESSAGE_H

// Homer's network messages: server -> client update, and the client's command message.
#include "Simp_Player_Message.h"
#include "Simp_PlayerEntityViews.h"
#include "Simp_ServerEntity_Player.h"

#include "Simp_Homer_Enums.h"
#include "Simp_ServerEntity_Homer.h"
#include "Simp_ClientEntity_Homer.h"

// Per-frame server update for Homer. The player update plus his calories, Helium Homer and Gummi Homer state, ball
// state and Homerball controls.
class Simp_Message_Homer_ClientUpdate : public Simp_Message_Player_ClientUpdate {
public:
    void FillIn_Homer(const Simp_ServerEntity_Homer *pxHomer);
    void Extract_Homer(Simp_ClientEntity_Homer *pxHomer, float fServerTime) const;

    float m_fHomerCalories;
    float m_fHelium;
    float m_fGummi;
    SIMP_HOMER_STATE m_eBallState;
    int m_iHomerballToggleControl;
    int m_iHomerballSpeedControl;
    int m_iHomerballCalorieControl;
};
typedef char HomerClientUpdateSize[sizeof(Simp_Message_Homer_ClientUpdate) == 0xac ? 1 : -1];

// Homer client -> server command. The player command plus his ball, Helium Homer and Gummi Homer toggles, and the
// gummi blast request.
class Simp_ClientEntity_Homer_CommandMessage : public Simp_ClientEntity_Player_CommandMessage {
public:
    void FillIn_HomerCommand(const Simp_ClientEntity_Homer *pxHomer);

    union {
        unsigned int m_uHomerFlags;
        struct {
            unsigned int m_bBallToggle : 1;
            unsigned int m_bHeliumToggle : 1;
            unsigned int m_bGummiToggle : 1;
            unsigned int m_bRequestGummiBlast : 1;
            unsigned int m_uHomerUnusedBits : 28;
        };
    };
};
typedef char HomerCommandMessageSize[sizeof(Simp_ClientEntity_Homer_CommandMessage) == 0x28 ? 1 : -1];

#endif
