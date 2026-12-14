#ifndef SIMP_SERVERENTITY_LISA_H
#define SIMP_SERVERENTITY_LISA_H
// Server-side Lisa, with her Hand of Buddha.
#include "Simp_ServerEntity_Player.h"

class Simp_ServerEntity_HandOfBuddha;
class Simp_Msg_Damage;

//-----------------------------------------------------------------------------
// Purpose: Server-side Lisa. Holds the Hand of Buddha she's using. Every server Lisa is kept in s_xList.
//-----------------------------------------------------------------------------
class Simp_ServerEntity_Lisa : public Simp_ServerEntity_Player {
public:
    Simp_ServerEntity_Lisa(unsigned int uGuid);
    virtual ~Simp_ServerEntity_Lisa();
    virtual void Update();
    void StopUsingHandOfBuddha();
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxMsg);
    virtual void TakeDamageByMessage(const Simp_Msg_Damage *pxMsg);
    short GetHandOfBuddhaLevel() const;
    void StartUsingHandOfBuddha(Simp_ServerEntity_HandOfBuddha *pxHoB);
    virtual void MakeClientUpdateMessage();
    virtual unsigned int GetPowerPickupPFX();
    virtual Asura_Vector_3 GetRumblerPosition();
    // True while Lisa is using the Hand of Buddha.
    bool IsUsingHOB() const { return m_pxHoBInstance != 0; }
    Simp_ServerEntity_HandOfBuddha *m_pxHoBInstance;   // 0xE8 the Hand of Buddha in use, or 0

    static Asura_Hashed_List<Simp_ServerEntity_Lisa> s_xList;
    // Every server Lisa, and the lookup by guid.
    static Asura_Hashed_List<Simp_ServerEntity_Lisa> *GetList() { return &s_xList; }
    static Simp_ServerEntity_Lisa *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
};
typedef char ServerLisaHoBOffset[(unsigned)&((Simp_ServerEntity_Lisa *)0)->m_pxHoBInstance == 0xe8 ? 1 : -1];
typedef char SimpServerEntityLisaSize[sizeof(Simp_ServerEntity_Lisa) == 344 ? 1 : -1];

#endif
