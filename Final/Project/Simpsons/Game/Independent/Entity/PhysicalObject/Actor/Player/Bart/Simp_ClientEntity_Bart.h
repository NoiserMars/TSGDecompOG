#ifndef SIMP_CLIENTENTITY_BART_H
#define SIMP_CLIENTENTITY_BART_H

#include "Simp_ClientEntity_Player.h"
#include "Simp_Projectile_Enums.h"

class Asura_Animation;
class Asura_Attractor_Compiled;

//-----------------------------------------------------------------------------
// Purpose: Client-side Bart. Adds slingshot and ammo, Bartman cape and gliding, the wire grab object, and the
//          grapple beam with the grapple attractors in reach.
//-----------------------------------------------------------------------------
class Simp_ClientEntity_Bart : public Simp_ClientEntity_Player {
public:
    Simp_ClientEntity_Bart();
    void SetupMoves();
    virtual ~Simp_ClientEntity_Bart();
    static void Create(const Asura_Message *pxMsg);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual unsigned int GetTargettingDamageTypes() const;
    virtual void UpdateMotionAnims();
    virtual Asura_AnimationController_Animation *PlayAnim(unsigned int uAnimID, unsigned int uFlags, float fTweenTime,
        bool bUsingActualHashID, unsigned int uPriority, bool bForceStart, bool bPrimary, float fTweenOutTime,
        bool bAnimatedTween, float fStartTime, float fEndTime, float fAnimDuration, bool bAllowMultipleInstances);
    virtual bool GetAimEuler(Asura_Euler_3 &xEuler) const;
    virtual bool PreventPosing() const;
    virtual const Asura_Euler_3 &GetPosingAimLimitsHigh() const;
    virtual const Asura_Euler_3 &GetPosingAimLimitsLow() const;
    virtual const Asura_Euler_3 &GetPosingHeadLimitsHigh() const;
    virtual const Asura_Euler_3 &GetPosingHeadLimitsLow() const;
    virtual void UpdateCommandData();
    void FireSlingshot();
    virtual void MakeCommandMessageForServer();
    // Used by the grapple moves.
    void RequestBartman();
    void DismissBartman();
    // Makes the cape use its second version while set.
    void SetForceUseV2Cape(bool bForce);
    // Lets the cape use its second version (while gliding).
    void SetAllowUseV2Cape(bool bAllow);
    // For the wire grab moves. Brings the wire grab object out (sparking while moving) and puts it away.
    void RequestWireGrab(bool bDisplaySparks);
    void DismissWireGrab();
    void RemoveWiregrab();
    virtual void Update();
    virtual void Render();
    void UpdateGrappleAttractors();
    static void _GrappleAttractor_Callback(void *pData, const Asura_Attractor_Compiled *const pxAttractor);
    virtual float GetHeight() const;
    void AttachSlingshot();
    void DetachSlingshot(bool bInstant);
    void SetAmmoCount(unsigned int uCount, SIMP_PROJECTILE eProjectile);
    unsigned int GetAmmoCount(SIMP_PROJECTILE eProjectile) const;
    // Current ammo type.
    SIMP_PROJECTILE GetAmmoType() const;
    // True for the ammo types Bart unlocks beyond his first ones.
    static bool IsAlternateAmmo(SIMP_PROJECTILE eProjectile);
    void AddBartmanPFXAttachments();
    void RemoveBartmanPFXAttachments();
    void UpdateBartmanCapePFX();
    static void AddConsoleCommands();
    void CreateGrappleBeam(const Asura_Vector_3 &xGrappleTarget);
    void DestroyGrappleBeam();
    virtual void FireRadialPFX();
    virtual void OnVisibilityChanged();
    virtual bool CanGlide();
    virtual void SetCanGlide(bool bCanGlide);
    virtual unsigned int GetImmunityPFX();

    // Slingshot and wrist rocket damage, with normal and special ammo.
    static float s_fSlingshotDamage, s_fWristRocketDamage, s_fSlingshotSpecialDamage, s_fWristRocketSpecialDamage;

    static Asura_Hashed_List<Simp_ClientEntity_Bart> s_xList;

    union {
        unsigned int m_uBartFlags;                      // 0x2CC
        struct {
            unsigned int m_bGlideRequested : 1;         // Bart asks to glide
            unsigned int m_bBartWingsSpeedBoost : 1;    // Bart asks for a wings speed boost
            unsigned int m_bTurnAroundRequested : 1;
            unsigned int m_bBartmanPFXActive : 1;
            unsigned int m_bHasWireGrabObjectOut : 1;
            unsigned int m_bForceUseV2Cape : 1;
            unsigned int m_bAllowUseV2Cape : 1;
            unsigned int m_bRemoveWireGrabRequested : 1;
            unsigned int m_uUnusedBartFlags : 24;
        };
    };
private:
    unsigned int m_uUnused2D0;             // 0x2D0
public:
    float m_fSlingshotCharge;                           // 0x2D4
    int m_eSlingshotState;                              // 0x2D8 a SLINGSHOT_STATE
    float m_fSlingshotIdleTimer;                        // 0x2DC
    float m_fMaxCapeFallSpeed;                          // 0x2E0
    int m_eCapeState;                                   // 0x2E4
    float m_fBartmanRemainingTime;                      // 0x2E8 time left as Bartman
    unsigned int m_auAmmoCounts[NUM_SIMP_PROJECTILES];  // 0x2EC
    unsigned int m_uGrappleBeamID;                      // 0x384
    float m_fGrappleLifetime;                           // 0x388
    Asura_Vector_3 m_xGrappleTarget;                    // 0x38C
    Asura_Animation *m_pxCapeAnimation;                 // 0x398
    unsigned int m_uCapeAnimControllerHash;             // 0x39C
    Asura_Animation *m_pxBeltAnimation;                 // 0x3A0
    Asura_Animation *m_pxWireGrabObjectAnimation;       // 0x3A4
    unsigned int m_uCapePFXTemplate;                    // 0x3A8
    Asura_Animation *m_pxSlingshotAnimation;            // 0x3AC
    unsigned int m_uSlingshotAnimHash;                  // 0x3B0
    unsigned int m_uSlingshotPlayerAnimHash;            // 0x3B4
    Asura_Vector_3 m_xLastGrappleAttractorCachePoint;   // 0x3B8 where the grapple attractors were last gathered
    unsigned int m_auGrappleAttractorIDs[16];           // 0x3C4 grapple attractors in reach
    unsigned int m_uNumGrappleAttractors;               // 0x404
    unsigned int m_uBestGrappleAttractorID;             // 0x408 999 when none
    unsigned int m_uGrappleAttractorNode;               // 0x40C best attractor's node
    float m_fGrappleAttractorCacheTimer;                // 0x410 time since the grapple attractors were gathered
    Asura_Vector_2 m_xBartWingsTiltDirection;           // 0x414 Bart Wings stick tilt
    float m_fFlakHitTimer;                              // 0x41C time left on a flak hit's slow-down
    bool m_bCanGlide;                                   // 0x420
};
// Layout checks
typedef char ClientBartCapeOffset[(unsigned)&((Simp_ClientEntity_Bart *)0)->m_fMaxCapeFallSpeed == 0x2e0 ? 1 : -1];
typedef char ClientBartAmmoOffset[(unsigned)&((Simp_ClientEntity_Bart *)0)->m_auAmmoCounts == 0x2ec ? 1 : -1];
typedef char ClientBartGrappleBeamOffset[(unsigned)&((Simp_ClientEntity_Bart *)0)->m_uGrappleBeamID == 0x384 ? 1 : -1];
typedef char ClientBartGrappleIDsOffset[(unsigned)&((Simp_ClientEntity_Bart *)0)->m_auGrappleAttractorIDs == 0x3c4 ? 1 : -1];
typedef char ClientBartBestGrappleOffset[(unsigned)&((Simp_ClientEntity_Bart *)0)->m_uBestGrappleAttractorID == 0x408 ? 1 : -1];
typedef char ClientBartGrappleNodeOffset[(unsigned)&((Simp_ClientEntity_Bart *)0)->m_uGrappleAttractorNode == 0x40c ? 1 : -1];
typedef char ClientBartCanGlideOffset[(unsigned)&((Simp_ClientEntity_Bart *)0)->m_bCanGlide == 0x420 ? 1 : -1];

#endif
