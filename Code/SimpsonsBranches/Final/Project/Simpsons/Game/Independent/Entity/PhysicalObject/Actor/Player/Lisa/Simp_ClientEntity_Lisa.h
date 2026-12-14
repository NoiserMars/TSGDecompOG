#ifndef SIMP_CLIENTENTITY_LISA_H
#define SIMP_CLIENTENTITY_LISA_H

#include "Simp_ClientEntity_Player.h"

//-----------------------------------------------------------------------------
// Purpose: Client-side Lisa. Adds her saxophone (breath, state, sound, rumble), her necklace particle effect
//          and the Hand of Buddha level.
//-----------------------------------------------------------------------------
class Simp_ClientEntity_Lisa : public Simp_ClientEntity_Player {
public:
    enum SAX_STATE { SAX_AWAY, SAX_DRAW, SAX_IDLE, SAX_FIRE, SAX_CONCEAL, SAX_NUM };

    Simp_ClientEntity_Lisa();
    virtual ~Simp_ClientEntity_Lisa();
    static void Create(const Asura_Message *pxMsg);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual unsigned int GetTargettingDamageTypes() const;
    virtual void UpdateMotionAnims();
    virtual bool IsStrafing() const;
    virtual void UpdateCommandData();
    void HandleSax(bool bSaxRequested);
    virtual void InitOnModelAnim();
    virtual void UpdateOnModelAnim();
    void AttachSax(bool bAttachmentOnly);
    void DetachSax(bool bInstant);
    virtual void FireRadialPFX();
    virtual void OnVisibilityChanged();
    virtual bool CanSwitch() const;
    virtual unsigned int GetImmunityPFX();
    virtual float GetHeight() const { return 0.8f; }

    bool IsUsingHOB() const { return (m_uLisaFlags >> 30) & 1; }

    static Asura_Hashed_List<Simp_ClientEntity_Lisa> s_xList;

    union {                                 // 0x2CC
        unsigned int m_uLisaFlags;
        struct {
            unsigned int m_bTurnAroundRequested : 1;
            unsigned int m_bIsUsingHoB : 1;
        };
    };
    float m_fSaxBreath;                     // 0x2D0
    SAX_STATE m_eSaxState;                  // 0x2D4
    float m_fSaxIdleTimer;                  // 0x2D8
private:
    int m_iSaxSoundHandle;                  // 0x2DC sax sound currently playing
    int m_iSaxRumbleHandle;                 // 0x2E0 sax rumble currently playing
public:
    // Last Hand of Buddha level, kept after the hand is gone. The motion animation is picked from it.
    short m_sLastHoBLevel;                  // 0x2E4
    short m_sCurrentHoBLevel;               // 0x2E6
    int m_iLisaNecklacePFXID;               // 0x2E8
    Asura_Animation *m_pxSaxAnimation;      // 0x2EC
    unsigned int m_uSaxAnimHash;            // 0x2F0
    unsigned int m_uSaxPlayerAnimHash;      // 0x2F4 player animation that goes with the sax
};
// Layout checks
typedef char ClientLisaFlagsOffset[(unsigned)&((Simp_ClientEntity_Lisa *)0)->m_uLisaFlags == 0x2cc ? 1 : -1];
typedef char ClientLisaSaxOffset[(unsigned)&((Simp_ClientEntity_Lisa *)0)->m_fSaxBreath == 0x2d0 ? 1 : -1];
typedef char ClientLisaHoBLevelOffset[(unsigned)&((Simp_ClientEntity_Lisa *)0)->m_sCurrentHoBLevel == 0x2e6 ? 1 : -1];
typedef char ClientLisaSaxPlayerAnimOffset[(unsigned)&((Simp_ClientEntity_Lisa *)0)->m_uSaxPlayerAnimHash == 0x2f4 ? 1 : -1];

#endif
