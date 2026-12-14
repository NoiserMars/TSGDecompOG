#ifndef SIMP_CLIENTENTITY_MARGE_H
#define SIMP_CLIENTENTITY_MARGE_H

#include "Simp_ClientEntity_Player.h"
#include "Simp_Marge_Enums.h"
class Asura_Animation;

// Stages of Marge's bullhorn animation.
enum HORN_STATE {
    HS_BULLHORN_AWAY, HS_BULLHORN_DRAW, HS_BULLHORN_IDLE, HS_BULLHORN_FIRE, HS_BULLHORN_CONCEAL, HS_NUMBER_OF_STATES
};

//-----------------------------------------------------------------------------
// Purpose: Client-side Marge. Adds her mob count, Maggie (carried on a linked animation, put down and picked
//          up again), the bullhorn and its particle effect, and her hair and necklace particle effects.
//-----------------------------------------------------------------------------
class Simp_ClientEntity_Marge : public Simp_ClientEntity_Player {
public:
    Simp_ClientEntity_Marge();
    virtual ~Simp_ClientEntity_Marge();
    static void AddConsoleCommands();
    virtual void Render();
    static void Create(const Asura_Message *pxMsg);
    virtual void UpdateCamera();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void MakeCommandMessageForServer();
    virtual bool CanCurrentlyUseMoves() const;
    virtual unsigned int GetTargettingDamageTypes() const;
    virtual void UpdateMotionAnims();
    virtual void UpdateCommandData();
    virtual void GetLedgeHandOffset(Asura_Vector_3 &xOffset, bool bLeftHand) const;
    void IssueMobOrder();
    void FetchMaggie();
    void AttachHorn(bool bAttachmentOnly);
    void DetachHorn(bool bInstant);
    virtual void InitOnModelAnim();
    virtual void UpdateOnModelAnim();
    virtual void FireRadialPFX();
    virtual void OnVisibilityChanged();
    virtual bool CanSwitch() const;
    virtual unsigned int GetImmunityPFX();
    virtual float GetHeight() const { return 1.5f; }

    static Asura_Hashed_List<Simp_ClientEntity_Marge> s_xList;
    static bool s_bMobRecruitShowRange;
    static float s_fMobRecruitRangeHeight;
    static float s_fMobRecruitRadius;
    static float s_fMobRecruitAngleInDegrees;
    static unsigned int s_uMobRecruitNumberOfSegments;

    union {
        unsigned int m_uMargeFlags;                                     // 0x2CC
        struct { unsigned int m_bTurnAroundRequested : 1; };
    };
    unsigned int m_uMobCount;                                           // 0x2D0 size of Marge's mob
    SIMP_MARGE_MAGGIE_STATE m_eMaggieState;                             // 0x2D4
    HORN_STATE m_eHornState;                                            // 0x2D8
    Asura_Animation *m_pxHornAnimation;                                 // 0x2DC
    unsigned int m_xHornPlayerAnimHash;                                 // 0x2E0
    float m_fHornIdleTimer;                                             // 0x2E4
    unsigned int m_uHornPFXID;                                          // 0x2E8
    float m_fHornPFXTimer;                                              // 0x2EC
    Asura_Animation *m_pxMaggieAnimation;                               // 0x2F0
    unsigned int m_uMaggieAnimHash;                                     // 0x2F4
    float m_fMaggieFidgetTimer;                                         // 0x2F8
    int m_iMargeHair1PFXID;                                             // 0x2FC
    int m_iMargeHair2PFXID;                                             // 0x300
    int m_iMargeHair3PFXID;                                             // 0x304
    int m_iMargeNecklacePFXID;                                          // 0x308
};
typedef char ClientMargeMaggieOffset[(unsigned)&((Simp_ClientEntity_Marge *)0)->m_eMaggieState == 0x2d4 ? 1 : -1];
typedef char ClientMargeNecklaceOffset[(unsigned)&((Simp_ClientEntity_Marge *)0)->m_iMargeNecklacePFXID == 0x308 ? 1 : -1];

#endif
