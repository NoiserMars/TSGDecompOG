#ifndef SIMP_BART_MESSAGE_H
#define SIMP_BART_MESSAGE_H

// Bart's network messages (server-to-client update, client command).
#include "Simp_Player_Message.h"
#include "Simp_PlayerEntityViews.h"
#include "Simp_ServerEntity_Player.h"

#include "Simp_Projectile_Enums.h"
#include "Simp_ServerEntity_Bart.h"
#include "Simp_ClientEntity_Bart.h"

// Per-frame server update for Bart. The player update plus his cape fall speed and ammo counts.
class Simp_Message_Bart_ClientUpdate : public Simp_Message_Player_ClientUpdate {
public:
    void FillIn_Bart(const Simp_ServerEntity_Bart *pxBart);
    void Extract_Bart(Simp_ClientEntity_Bart *pxBart, float fTime) const;

    float m_fMaxCapeFallSpeed;
    unsigned char m_aucAmmoCounts[12];
};
typedef char BartClientUpdateSize[sizeof(Simp_Message_Bart_ClientUpdate) == 0xa0 ? 1 : -1];

// Bart client -> server command. The player command plus whether he's Bartman.
class Simp_ClientEntity_Bart_CommandMessage : public Simp_ClientEntity_Player_CommandMessage {
public:
    void FillIn_BartCommand(const Simp_ClientEntity_Bart *pxBart);

    bool m_bIsBartman;
};

#endif
