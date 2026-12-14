#ifndef SIMP_SERVERENTITY_BART_H
#define SIMP_SERVERENTITY_BART_H

#include "Simp_ServerEntity_Player.h"
#include "Simp_Projectile_Enums.h"

class Asura_Message;
class Asura_Chunk_Stream;

//-----------------------------------------------------------------------------
// Purpose: Server-side Bart. Adds slingshot ammo (up to s_uAmmoLimit of each kind), cape fall speed, the Bartman
// flag, and the position the ring clouds (Bart Wings) test him against.
//-----------------------------------------------------------------------------
class Simp_ServerEntity_Bart : public Simp_ServerEntity_Player {
public:
    Simp_ServerEntity_Bart(unsigned int uGuid);
    virtual ~Simp_ServerEntity_Bart();
    virtual void Update();
    // Lets the ring clouds see where he's moved since the last frame.
    void UpdateForBartRings();
    void AddAmmo(unsigned int uAmount, SIMP_PROJECTILE eProjectile);
    unsigned int GetAmmoCount(SIMP_PROJECTILE eProjectile) const;
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void MakeClientUpdateMessage();
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual unsigned int GetPowerPickupPFX();
    static Asura_Hashed_List<Simp_ServerEntity_Bart> s_xList;
    static Asura_Hashed_List<Simp_ServerEntity_Bart> *GetList() { return &s_xList; }
    // Most ammo of one kind Bart can carry (99). Defined in Simp_ServerEntity_Bart.cpp.
    static const unsigned int s_uAmmoLimit;
    float m_fMaxCapeFallSpeed;                                         // 0xE8
    unsigned int m_auAmmoCounts[38];                                   // 0xEC one count per projectile
    Asura_Vector_3 m_xPrevPositionForBartRing;                         // 0x184
    bool m_bIsBartman;                                                 // 0x190
};
// Layout checks
typedef char ServerBartCapeOffset[(unsigned)&((Simp_ServerEntity_Bart *)0)->m_fMaxCapeFallSpeed == 0xe8 ? 1 : -1];
typedef char ServerBartAmmoOffset[(unsigned)&((Simp_ServerEntity_Bart *)0)->m_auAmmoCounts == 0xec ? 1 : -1];
typedef char ServerBartRingPositionOffset[(unsigned)&((Simp_ServerEntity_Bart *)0)->m_xPrevPositionForBartRing == 0x184 ? 1 : -1];
typedef char ServerBartBartmanOffset[(unsigned)&((Simp_ServerEntity_Bart *)0)->m_bIsBartman == 0x190 ? 1 : -1];
typedef char ServerBartSize[sizeof(Simp_ServerEntity_Bart) == 512 ? 1 : -1];

#endif
