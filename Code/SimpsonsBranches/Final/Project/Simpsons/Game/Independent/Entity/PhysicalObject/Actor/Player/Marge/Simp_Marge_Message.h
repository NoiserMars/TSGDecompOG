#ifndef SIMP_MARGE_MESSAGE_H
#define SIMP_MARGE_MESSAGE_H

// Marge's network messages: server -> client update, and the client's command message.
#include "Simp_Player_Message.h"
#include "Simp_PlayerEntityViews.h"
#include "Simp_ServerEntity_Player.h"

#include "Simp_Marge_Enums.h"
#include "Simp_ServerEntity_Marge.h"
#include "Simp_ClientEntity_Marge.h"

// Per-frame server update for Marge. Just the player update, nothing added.
class Simp_Message_Marge_ClientUpdate : public Simp_Message_Player_ClientUpdate {
public:
    void FillIn_Marge(const Simp_ServerEntity_Marge *pxMarge);
    void Extract_Marge(Simp_ClientEntity_Marge *pxMarge, float fTime) const;
};

// Command the Marge client sends to the server: the player command plus Maggie's state.
class Simp_ClientEntity_Marge_CommandMessage : public Simp_ClientEntity_Player_CommandMessage {
public:
    void FillIn_MargeCommand(const Simp_ClientEntity_Marge *pxMarge);

    SIMP_MARGE_MAGGIE_STATE m_eMaggieState;
};
typedef char MargeCommandMessageSize[sizeof(Simp_ClientEntity_Marge_CommandMessage) == 0x28 ? 1 : -1];

#endif
