#ifndef SIMP_CLIENTENTITY_HOMER_H
#define SIMP_CLIENTENTITY_HOMER_H

#include "Simp_ClientEntity_Player.h"
#include "Simp_Homer_Enums.h"

class Asura_Animation;
class Asura_AnimTable;
class Asura_Cutscene_Track;
class Asura_PFX_Entity_Effect;
class Asura_AnimationController_Animation;
class Asura_Sound_Event;
class Simp_Homer_Homerball;

//-----------------------------------------------------------------------------
// Purpose: Client-side Homer. Adds his powers (Homerball rolling/charging/slamming, Helium Homer, Gummi Homer),
//          calories, the Homerball roll sound, and what the Homerball last hit.
//-----------------------------------------------------------------------------
class Simp_ClientEntity_Homer : public Simp_ClientEntity_Player {
public:
    Simp_ClientEntity_Homer();
    virtual ~Simp_ClientEntity_Homer();
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void InitialiseFromUpdateMsg(const Asura_Message *pxMsg);
    virtual void Render();
    virtual void TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation);
    virtual void OnVisibilityChanged();
    virtual void UpdateMotionAnims();
    virtual bool CanCurrentlyUseMoves() const;
    virtual Asura_Animation *GetAnimationForPFXAttachments();
    virtual void SetBBType(SIMP_BB_TYPE eType);
    virtual void FireRadialPFX();
    virtual float GetShadowPFXScale();
    virtual Asura_Vector_3 GetFeetPos() const;
    virtual float GetHeightForCamera() const;
    virtual Asura_Animation *GetCurrentAnim();
    virtual unsigned int GetTargettingDamageTypes() const;
    virtual bool TargetOnCamera() const;
    virtual float GetHeight() const;
    virtual void UseExternalControlObject(bool bUse);
    virtual bool CanSwitch() const;
    virtual void UpdateRenderingPosition();
    virtual bool IsRadialAttackAvailable() const;
    virtual void UpdateRadialAttack();
    virtual bool GetThoughtBubbleSourceScreenPosition(Asura_Vector_2 &xOutPosition, float &fDistanceFromCamera);
    virtual void UpdateCommandData();
    virtual void UpdateJumpRequest(const Simp_Player_ControlData *pxControlData);
    virtual void MakeCommandMessageForServer();
    virtual unsigned int GetImmunityPFX();

    virtual const Asura_Vector_3 *GetRenderPosition() const;
    virtual const Asura_Matrix_3x3 *GetRenderOrientation() const;
    virtual void SetCalories(float fCalories);
    virtual float GetCalories();
    virtual int GetHomerballToggleControl();
    virtual void SetHomerballToggleControl(int iControl);
    virtual void SetHomerballSpeedControl(int iControl);
    virtual void SetHomerballCalorieControl(int iControl);

    static void AddConsoleCommands();
    static void Create(const Asura_Message *pxMsg);
    static Asura_Hashed_List<Simp_ClientEntity_Homer> s_xList;
    static const Asura_Sound_Event *m_pxHomerballRollSoundLoop;
    // Finds a client Homer by his entity GUID, skipping destroyed and deleted entries.
    static const Simp_ClientEntity_Homer *FindEntity(unsigned int guid)
    {
        const Simp_ClientEntity_Homer *homer;
        Asura_Hashed_Node<Simp_ClientEntity_Homer> *node;
        if (guid == 999) return 0;
        for (node = s_xList.m_ppxHeadOfList[guid & (s_xList.m_uHashSize - 1)]; node; node = node->m_pxNext) {
            homer = node->m_pxObject;
            if (guid == homer->Guid && !((homer->m_uClassificationAndFlags >> 15) & 1) && !node->m_bDeleted)
                return homer;
        }
        return 0;
    }

    void UpdateHomerballSlam();
    void UpdateHomerballCharge();
    void UpdateHomerballDynamics();
    void UpdateHomerballRotation();
    void ClampHomerballVelocity();
    void UpdateHomerballSounds();
    void InitialiseHomerBowling();
    void UpdateHomerBowlingDynamics();
    void UpdateHeliumballDynamics();
    void UpdateGummiDynamics();
    void DealHomerballDamage(float fRadius);
    void ChangeBallState(SIMP_HOMER_STATE eBallState, bool bForce);
    Asura_AnimationController_Animation *PlayHeliumAnim(unsigned int uAnimID, unsigned int uFlags, float fTweenTime,
                                                        bool bForceStart, unsigned int *puHashStore,
                                                        unsigned int uGroupHash);
    // Which form Homer is in. Homerball (plain or fire), Helium Homer, either of those, or Gummi Homer.
    bool IsFatBall() const { return m_eBallState == SIMP_HOMER_FAT_BALL || m_eBallState == SIMP_HOMER_FIRE_BALL; }
    bool IsHeliumBall() const { return m_eBallState == SIMP_HOMER_HELIUM_BALL; }
    bool IsInBall() const { return IsFatBall() || IsHeliumBall(); }
    bool IsGummi() const { return m_eBallState == SIMP_HOMER_GUMMI; }
    inline bool IsBallForm() const;
    inline void ResetHomerballHits();
    void SetGummi(float fGummi);
    bool CanDoInAirSlam() const;
    bool TestBBChange(SIMP_BB_TYPE eFrom, SIMP_BB_TYPE eTo, Asura_Vector_3 &xPosition, bool bTest) const;
    inline void SendDrainMessage(float fAmount, const SIMP_HOMER_STATE &eBallState) const;

public:
    union {                                         // 0x2CC
        unsigned int m_uHomerFlags;
        struct {
            unsigned int m_bHomerballRequested : 1;
            unsigned int m_bHeliumRequested : 1;
            unsigned int m_bGummiRequested : 1;
            unsigned int m_bChargeRequested : 1;
            unsigned int m_bSlamming : 1;
            unsigned int m_bGummiShoot : 1;
            unsigned int m_bGummiBlast : 1;
            unsigned int m_bRequestGummiBlast : 1;
            unsigned int m_bGummiWasOnFloor : 1;
            unsigned int m_bLeavingBallState : 1;
            unsigned int m_bGummiFlinching : 1;
            unsigned int m_bHomerballStationary : 1;
            unsigned int m_bCharging : 1;
            unsigned int m_bHeliumBumped : 1;
            unsigned int m_bUnusedBit14 : 1;
            // Set while a change out of Gummi Homer or Helium Homer waits for the leaving animation.
            unsigned int m_bBallStateChangePending : 1;
            unsigned int m_uHomerUnusedBits : 16;
        };
    };
private:
    unsigned int m_uUnused2D0;                 // 0x2D0
    // Set to 1 when a charge launches the Homerball, then counted down by frame time. Low-speed check skipped while
    // it's positive.
    float m_fChargeLaunchGraceTimer;                // 0x2D4
public:
    SIMP_HOMER_STATE m_eBallState;                  // 0x2D8
    SIMP_HOMER_STATE m_eLastBallState;              // 0x2DC
private:
    // Entities the Homerball has hit, and when. Reset to 999 and 0 when a charge or slam starts.
    unsigned int m_auHomerballHitGuids[8];          // 0x2E0
    float m_afHomerballHitTimes[8];                 // 0x300
    // Copy of a movement message, held back until the ball state changes, then passed to the movement system.
    Asura_Message *m_pxDeferredMovementMessage;     // 0x320
public:
    int m_uHomerballRollSoundLoopHandle;            // 0x324
    float m_fHomerballRollSoundLoopUpdateTimer;     // 0x328
    float m_fHomerballRollSoundLoopVolume;          // 0x32C
    float m_fHomerballPreviousSpeedSquared;         // 0x330
    float m_fSlamSquishCoefficient;                 // 0x334
    float m_fHomerCalories;                         // 0x338
    float m_fHelium;                                // 0x33C
    float m_fGummi;                                 // 0x340 gummi meter, 0..1000
    float m_fGummiSpeed;                            // 0x344
    float m_fHeliumBumpSoundTimer;                  // 0x348
    float m_fGummiAimPitch;                         // 0x34C
    float m_fGummiAimYaw;                           // 0x350
    int m_iHomerballToggleControl;                  // 0x354
    int m_iHomerballSpeedControl;                   // 0x358
    int m_iHomerballCalorieControl;                 // 0x35C
    Simp_Homer_Homerball *m_pxHomerBall;            // 0x360
    Asura_Vector_3 m_xPrevPosition;                 // 0x364
    Asura_Vector_3 m_xPendingImpulse;               // 0x370
    float m_fChargeEulerY;                          // 0x37C
    float m_fChargeTimer;                           // 0x380
    float m_fSlamSquishTimer;                       // 0x384
    float m_fAirborneTimer;                         // 0x388
    Asura_Animation *m_pxHeliumBall;                // 0x38C
    Asura_AnimTable *m_pxHeliumAnimTable;           // 0x390
    Asura_AnimTable *m_pxGummiAnimTable;            // 0x394
    Asura_Animation *m_apxHeliumBallAttaches[6];    // 0x398
    unsigned int m_uHeliumOneShotAnim;              // 0x3B0
    float m_fTimeOffFloor;                          // 0x3B4
    float m_fBowlingTrackTime;                      // 0x3B8
    Asura_Cutscene_Track *m_pxBowlingTrack;         // 0x3BC
    bool m_bInitialisedTrack;                       // 0x3C0
    unsigned int m_uBoostEffectID;                 // 0x3C4
    unsigned int m_uFireTrailEffectID;           // 0x3C8
    unsigned int m_uFireBoostEffectID;                 // 0x3CC
};

#endif
