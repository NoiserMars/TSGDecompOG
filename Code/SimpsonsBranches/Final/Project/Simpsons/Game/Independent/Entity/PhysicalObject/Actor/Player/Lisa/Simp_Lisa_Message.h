#ifndef SIMP_LISA_MESSAGE_H
#define SIMP_LISA_MESSAGE_H

// Lisa's network message (server -> client update).
#include "Simp_Player_Message.h"
#include "Simp_PlayerEntityViews.h"
#include "Simp_ServerEntity_Player.h"

#include "Simp_ServerEntity_Lisa.h"

#include "Simp_ClientEntity_Lisa.h"

// Per-frame server update for Lisa. The player update plus her Hand of Buddha level and whether she's using the
// Hand of Buddha.
class Simp_Message_Lisa_ClientUpdate : public Simp_Message_Player_ClientUpdate {
public:
    void FillIn_Lisa(const Simp_ServerEntity_Lisa *pxLisa);
    void Extract_Lisa(Simp_ClientEntity_Lisa *pxLisa, float fTime) const;

    short m_sCurrentHandOfBuddhaLevel;
    bool m_bUsingHoB;
};
typedef char LisaClientUpdateSize[sizeof(Simp_Message_Lisa_ClientUpdate) == 0x94 ? 1 : -1];

#endif
