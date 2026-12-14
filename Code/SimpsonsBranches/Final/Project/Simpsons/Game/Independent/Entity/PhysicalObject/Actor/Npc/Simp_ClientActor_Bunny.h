#ifndef SIMP_CLIENTACTOR_BUNNY_H
#define SIMP_CLIENTACTOR_BUNNY_H

#include "Simp_ClientEntity_Actor.h"
#include "Asura_HashedList.h"

class Asura_Animation;
class Asura_AnimationController_Animation;
class Asura_Message;

// Client half of the bunny actor: the Chocolate Bunny enemy and the White Chocolate Rabbit share it (same model,
// different textures). Shatter, shatter-idle and reform anims, remembers a requested punch. Every bunny kept in a list.
class Simp_ClientActor_Bunny : public Simp_ClientEntity_Actor {
public:
    Simp_ClientActor_Bunny();
    virtual ~Simp_ClientActor_Bunny();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Render();
    void PlayBunnyAnim(unsigned int uAnimID, unsigned int uFlags, float fTweenTime, unsigned int uPriority,
                       float fTweenOutTime, bool bAnimatedTween, float fStartTime, float fEndTime);
    static void Create(const Asura_Message *pxMsg);
    virtual void UpdateCodeAnimFlagEvents();
    virtual bool IsPunchRequested() const { return m_bBunnyAttackRequested; }
    virtual void RequestPunch(const bool bPunch) { m_bBunnyAttackRequested = bPunch; }
    // True while one of the bunny's shatter or reform animations is playing.
    bool IsPlayingBunnyAnim() const
    {
        return m_bPlayingBunnyShatterAnim || m_bPlayingBunnyShatterIdleAnim || m_bPlayingBunnyReformAnim;
    }

    static Asura_Hashed_List<Simp_ClientActor_Bunny> s_xList;

    union {                                                           // 0xD8
        unsigned int m_uBunnyFlags;
        struct {
            unsigned int m_bBunnyAttackRequested : 1;
            unsigned int m_bPlayingBunnyShatterAnim : 1;
            unsigned int m_bPlayingBunnyShatterIdleAnim : 1;
            unsigned int m_bPlayingBunnyReformAnim : 1;
            unsigned int SpareBits_BunnyFlags : 28;
        };
    };
    Asura_Animation *m_pxAnimForBunnyShatter;                          // 0xDC
    Asura_AnimationController_Animation *m_pxBunnyShatterAnimController;  // 0xE0
    float m_fBunnyShatterIdleTimer;                                    // 0xE4
};

// Layout checks
typedef char SimpClientActorBunnyFlags[(unsigned)&((Simp_ClientActor_Bunny *)0)->m_uBunnyFlags == 216 ? 1 : -1];
typedef char SimpClientActorBunnyTimer[(unsigned)&((Simp_ClientActor_Bunny *)0)->m_fBunnyShatterIdleTimer == 228 ? 1 : -1];

#endif
