#ifndef SIMP_CLIENTACTOR_BUDDYBART_H
#define SIMP_CLIENTACTOR_BUDDYBART_H

#include "Simp_ClientEntity_Actor.h"
#include "Asura_HashedList.h"

// Stages of buddy Bart's slingshot animation.
enum SLINGSHOT_STATE { SLINGSHOT_AWAY, SLINGSHOT_DRAW, SLINGSHOT_IDLE, SLINGSHOT_FIRE, SLINGSHOT_CONCEAL, SLINGSHOT_TOIDLE,
                       SLINGSHOT_NUM };

// Client-side buddy Bart. Slingshot draw/fire/put-away is its own animation. Keeps every buddy Bart in a list.
class Simp_ClientActor_BuddyBart : public Simp_ClientEntity_Actor {
public:
    Simp_ClientActor_BuddyBart();
    virtual ~Simp_ClientActor_BuddyBart();
    virtual bool IsBuddy(bool bCheck) const;
    virtual void Update();
    virtual void UpdateCodeAnimFlagEvents();
    void AttachSlingshot();
    void DetachSlingshot(bool bImmediately);
    void UpdateSlingshotState();
    virtual void OnVisibilityChanged();
    static Simp_ClientActor_BuddyBart *FindEntity(unsigned int guid);
    static Asura_Hashed_List<Simp_ClientActor_BuddyBart> s_xList;
    SLINGSHOT_STATE m_eSlingshotState;          // 0xD8
    float m_fSlingshotIdleTimer;                // 0xDC
    Asura_Animation *m_pxSlingshotAnimation;    // 0xE0
    unsigned int m_uSlingshotAnimHash;          // 0xE4
};

// Finds a buddy Bart by its entity GUID, skipping destroyed and deleted entries.
inline Simp_ClientActor_BuddyBart *Simp_ClientActor_BuddyBart::FindEntity(unsigned int guid)
{
    return FindAttractorParent(s_xList, guid);
}

#endif
