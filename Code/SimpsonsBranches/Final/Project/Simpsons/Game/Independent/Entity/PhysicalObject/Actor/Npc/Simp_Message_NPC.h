#ifndef SIMP_MESSAGE_NPC_H
#define SIMP_MESSAGE_NPC_H

// NPC client update message. Only the parts other files use are declared.
#include "Simp_Player_Message.h"

class Simp_ServerActor_NPC;
class Simp_ClientActor_NPC;

// NPC client update: the actor update plus the NPC's weapons, flinch sound and aim.
class Simp_Message_NPC_ClientUpdate : public Simp_Message_Actor_ClientUpdate {
public:
    void FillIn_NPC(const Simp_ServerActor_NPC *pxNPC);
    void Extract_NPC(Simp_ClientActor_NPC *pxNPC, float fTime) const;
    unsigned int m_uFlinchSoundHash;                            // 0x8C
    unsigned int m_uWeapon, m_uRangedWeapon, m_uTool;           // 0x90
    float m_fSecondsSpentInKnockdown;                           // 0x9C
    unsigned int m_uAnimToPlay;                                 // 0xA0
    Asura_Euler_3 m_xAimEuler;                                  // 0xA4
    float m_fStrafeHeading;                                     // 0xB0
    union {
        unsigned int m_uNPCFlags;                               // 0xB4
        struct {
            unsigned int m_bMobAttackRequested:1, m_bMobBuildRequested:1, m_bMobWaitRequested:1,
                m_bMobRangedAttackRequested:1, m_bUseAimEuler:1, m_bAimingRangedWeapon:1, m_bUseStrafeControl:1,
                m_bKeepWeaponAway:1, m_bCowering:1, m_bUseHeadAimEuler:1, SpareBits_NPCFlags:22;
        };
    };
};

#endif
