#ifndef SIMP_CLIENTENTITY_ACTOR_H
#define SIMP_CLIENTENTITY_ACTOR_H

#include "Asura_ClientEntity_PhysicalObject.h"
#include "Axon_Gamescene_AnimSequenceData.h"

class Asura_Animation;
class Asura_AnimationController_Animation;
class Asura_Euler_3;
class Asura_Physics_Object;
class Simp_Movement_System;
class Axon_Gamescene_AnimTemplate_Entry;
class Axon_Gamescene_FidgetAnimTemplate;
class Asura_AnimTable;

// SIMP_ALLEGIANCE, SIMP_CHARACTER_TYPE and SIMP_BB_TYPE are shared with the server chain.
#include "Simp_ActorEnums.h"
#include "Simp_ClientEntity_PhysicalObject.h"

//-----------------------------------------------------------------------------
// Purpose: Client half of every game character (players, buddies, NPCs). Plays anims from its animation table,
//          gamescene animation sequences and fidgets. Holds the request flags its moves read. Blinking, head/aim
//          posing, shadow effect, dialogue. Keeps every client actor in a list.
//-----------------------------------------------------------------------------
class Simp_ClientEntity_Actor : public Simp_ClientEntity_PhysicalObject {
public:
    Simp_ClientEntity_Actor();
    static Asura_Hashed_List<Simp_ClientEntity_Actor> s_xList;
    // Finds a client actor by its entity GUID.
    static Simp_ClientEntity_Actor *FindEntity(unsigned int guid);
    Simp_Movement_System *GetMovementSystem() const;
    bool IsInHeavyFlinchOrDazedMove() const;
    static bool IsPlayerCharacter(SIMP_CHARACTER_TYPE eType);
    void SendDazedMessage(const bool bSet, const bool bForce);
    void PlayHaloPFX() const;
    void SetSkin(const unsigned int uSkin);
    void UpdateEyelids();
    void InitialiseFromBlueprint(unsigned int uBlueprintHashID);
    void HandleGamesceneAnimSequenceData(const Axon_Gamescene_AnimSequenceData &xAnimSequenceData);
    void SetCurrentDialogueNameIndex(int iIndex);
    static void AddConsoleCommands();
    // Gives a buddy actor its moves.
    void SetupBuddyMoves();
    // Restarts the idle fidget timing.
    void ResetIdleFidgetVars();
    // True while a gamescene animation sequence is playing.
    bool PlayingGamesceneAnimSequence() const;
    // Restarts the actor's animations.
    void ResetAnimations(bool bStartIdles);
    // Minimum idle time before a random fidget can play.
    static const float s_fMinFidgetTime;
    // Blob shadow console variables.
    static float s_fMaxBlobShadowScale;
    static float s_fMinBlobShadowScale;
    static float s_fMaxBlobShadowDistance;
    static float s_fMinBlobShadowDistance;
    static float s_fBlobShadowBBSizeFactor;
    static float s_fBlobShadowCameraDistanceThreshold;
    void SyncToPlayer();
    void SetAnimTable(unsigned int uAnimTableHash);
    void SetCollisionObject(int iActorBBIndex);
    void RemoveAllAnimations();
    void UpdateGamesceneAnimSequence();
    void RenderGamesceneAnimSequence();
    // Average speed of an animation. Written to fAnimSpeed if the animation is found.
    bool GetAverageAnimSpeed(unsigned int uAnimID, float &fAnimSpeed, bool bUsingActualHashID) const;
    // Animation controller currently playing, or null.
    Asura_AnimationController_Animation *GetCurrentAnimationController();
    int GetCharacterType() const { return m_eCharacterType; }
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual ~Simp_ClientEntity_Actor();
    virtual bool LOSTest(const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput);
    virtual void SetTargetable(bool bTargetable);
    virtual void InitialiseFromUpdateMsg(const Asura_Message *pxMsg);
    virtual void Render();
    virtual void TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation);
    virtual void Update();
    virtual Asura_Vector_3 *GetCurrentPosition() const;
    virtual Asura_Matrix_3x3 *GetCurrentOrientation() const;
    virtual void GetCurrentVelocity(Asura_Vector_3 &xVelocity) const;
    virtual bool IsJumpPermitted() const;
    virtual bool IsPunchRequested() const;
    virtual void RequestPunch(const bool bPunch) { m_bPunchRequested = bPunch; }
    virtual bool GetIsTargetable() const;
    virtual bool IsRequestingAttractor() const;
    virtual Asura_AnimationController_Animation *PlayAnim(unsigned int uAnimID, unsigned int uFlags, float fTweenTime, bool bUsingActualHashID,
        unsigned int uPriority, bool bForceStart, bool bPrimary, float fTweenOutTime, bool bAnimatedTween, float fStartTime, float fEndTime, float fAnimDuration, bool bAllowMultipleInstances);
    virtual unsigned int GetDefaultAnim() const;
    // Height of the actor's shadow below it.
    float GetShadowYPosition(float *pfHeightAboveGround, float fMaxHeight) const;
    virtual bool IsUsingActualHashID() const;
    virtual unsigned int GetCurrentAnimTablePage() const;
    virtual unsigned int GetMovementAnimationGroup() const;
    virtual void SetBBType(SIMP_BB_TYPE eType);
    virtual float GetHeight() const;
    virtual bool CanCurrentlyUseMoves() const;
    virtual void SetAlpha(float fAlpha);
    virtual unsigned int GetFidgetHashID() const;
    virtual void ClearFidgetHash();
    virtual void FireRadialPFX();
    virtual void OnVisibilityChanged();
    virtual void UpdateAnimFlagEvents();
    virtual void UpdateCodeAnimFlagEvents();
    virtual void UpdateShadowPFX();
    virtual float GetShadowPFXScale();
    virtual bool IsBuddy(bool bCheck) const;
    virtual void UnlinkAllPFX(Asura_Animation *pxAnimation);
    virtual unsigned int GetSecondaryDialogueGuid();
    virtual void InitOnModelAnim();
    virtual void UpdateMotionAnims();
    virtual void UpdateOnModelAnim();
    virtual void UpdateBartFireSlingshotSound(bool bBuddy);
    virtual Asura_Animation *AllocateAnim(unsigned int uSkinHashID) const;
    virtual void UpdateDialogue();
    virtual void UpdatePosing();
    virtual bool PreventPosing() const;
    virtual const Asura_Euler_3 &GetPosingAimLimitsHigh() const;
    virtual const Asura_Euler_3 &GetPosingAimLimitsLow() const;
    virtual const Asura_Euler_3 &GetPosingHeadLimitsHigh() const;
    virtual const Asura_Euler_3 &GetPosingHeadLimitsLow() const;
    virtual bool GetAimEuler(Asura_Euler_3 &xEuler) const;
    virtual bool GetHeadEuler(Asura_Euler_3 &xEuler) const;

    Asura_AnimationController_Animation *m_pxCurrAnim;          // 0x14
    Simp_Movement_System *m_pxMovementSystem;                               // 0x18 actor's moves
    Axon_Gamescene_AnimSequenceData m_xPendingAnimSequenceData;             // 0x1C
    Axon_Gamescene_AnimSequenceData m_xCurrentAnimSequenceData;             // 0x34
    Axon_Gamescene_AnimTemplate_Entry *m_pxCurrentAnimationTemplateEntry;   // 0x4C
    Axon_Gamescene_FidgetAnimTemplate *m_pxCurrentFidgetAnimationTemplate;  // 0x50
    float m_fGamesceneAnimSequenceFidgetTimer;                              // 0x54
    float m_fGamesceneAnimSequenceFidgetDurationTimer;                      // 0x58
    unsigned int m_uCurrentGamesceneAnimControllerHash;                     // 0x5C
    union {                                                                 // 0x60
        unsigned int m_uFlags;
        struct {
            // Request bits. Set from input or the AI, read by the moves' ShouldStart tests.
            unsigned int m_bIsDazed:1, m_bIsFlinching:1, m_bJumpRequested:1, m_bInAirJumpRequested:1,
                m_bPunchRequested:1, m_bPlayerSwitchRequested:1, m_bUseRequested:1,
                m_bReachedUsePosition:1, m_bGrappleRequested:1, m_bCanDie:1,
                m_bRangedFireRequested:1, m_bIsInMob:1, m_bCanSwitch:1,
                m_bUsingActualHashID:1, m_bOnModelAnimInitialised:1,
                m_bEyesClosed:1, m_bHasEyelids:1, m_bIsMobable:1,
                m_bSkipNextPrimaryTween:1;
            // m_bIsAnnouncer is worked out once, when the dialogue name is first set. m_bComboRequested gets set by
            // the brain's melee combo, and the punch-combo moves test and clear it.
            unsigned int m_bIsTargetable:1, m_bIsAnnouncer:1,
                m_bAnnouncerStateInitialised:1, m_bComboRequested:1,
                // The dazed knockdown keeps a dead owner dazed unless bit 8 is set.
                m_bFadeAfterDeath:1, m_bOnModelUseCameraForward:1, m_uClientActorFlagsSpare:7;
        };
    };
    Asura_AnimTable *m_pxAnimTable;                     // 0x64
    unsigned int m_uCurrentAnimControllerHash;          // 0x68
    unsigned int m_uCurrentAnimTablePage;               // 0x6C
    Asura_Animation *m_pxAnimForOtherCamera;            // 0x70
    unsigned int m_uShadowPFXID;                        // 0x74
    unsigned int m_uSecondaryShadowPFXID;               // 0x78 second shadow effect, remade if its template changes
    unsigned int m_uSecondaryShadowTemplateHash;        // 0x7C
    unsigned int m_uCodeAnimFlags;                      // 0x80
    float m_fInitialHealth;                             // 0x84
    SIMP_ALLEGIANCE m_eAllegiance;                      // 0x88
    SIMP_CHARACTER_TYPE m_eCharacterType;               // 0x8C
    SIMP_BB_TYPE m_eBoundingBoxType;                    // 0x90
    Asura_Vector_3 m_xLastActorLinVelocity;             // 0x94
    unsigned int m_uOnModelAnimHash;                    // 0xA0
    unsigned int m_uActorBlueprintHashID;               // 0xA4
    unsigned int m_uUseGuid;                            // 0xA8
    float m_fStunTimer;                                 // 0xAC
    float m_fEyelidTimer;                               // 0xB0
    float m_fDelayBeforeBlink;                          // 0xB4
    float m_fFidgetTimer;                               // 0xB8 times the fidget animations
    unsigned int m_uFidgetHash;                         // 0xBC selected fidget animation
    unsigned int m_uCurrentForcedLeftEyeAttachID;       // 0xC0
    unsigned int m_uCurrentForcedRightEyeAttachID;      // 0xC4
    int m_iCurrentDialogueNameIndex;                    // 0xC8
    unsigned int m_uDialogueAnimHash;                   // 0xCC
    float m_fShadowYPosition;                           // 0xD0 ground height under the actor, for its shadow
    short m_sShadowMaterialID;                          // 0xD4 material under the actor
};

inline Simp_ClientEntity_Actor *Simp_ClientEntity_Actor::FindEntity(unsigned int guid)
{
    return FindAttractorParent(s_xList, guid);
}

// Layout checks
#define SIMP_CLIENT_OFFSET(type, field, offset) \
    typedef char Check_##type##_##field[(unsigned)&((type *)0)->field == offset ? 1 : -1]
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_pxCurrAnim, 20);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_pxMovementSystem, 24);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_xPendingAnimSequenceData, 28);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_xCurrentAnimSequenceData, 52);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_pxCurrentAnimationTemplateEntry, 76);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_pxCurrentFidgetAnimationTemplate, 80);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_fGamesceneAnimSequenceFidgetTimer, 84);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_fGamesceneAnimSequenceFidgetDurationTimer, 88);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uCurrentGamesceneAnimControllerHash, 92);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uFlags, 96);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_pxAnimTable, 100);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uCurrentAnimControllerHash, 104);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uCurrentAnimTablePage, 108);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_pxAnimForOtherCamera, 112);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uShadowPFXID, 116);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uSecondaryShadowPFXID, 120);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uSecondaryShadowTemplateHash, 124);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uCodeAnimFlags, 128);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_fInitialHealth, 132);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_eAllegiance, 136);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_eCharacterType, 140);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_eBoundingBoxType, 144);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_xLastActorLinVelocity, 148);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uOnModelAnimHash, 160);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uActorBlueprintHashID, 164);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uUseGuid, 168);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_fStunTimer, 172);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_fEyelidTimer, 176);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_fDelayBeforeBlink, 180);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_fFidgetTimer, 184);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uFidgetHash, 188);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uCurrentForcedLeftEyeAttachID, 192);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uCurrentForcedRightEyeAttachID, 196);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_iCurrentDialogueNameIndex, 200);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_uDialogueAnimHash, 204);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_fShadowYPosition, 208);
SIMP_CLIENT_OFFSET(Simp_ClientEntity_Actor, m_sShadowMaterialID, 212);
#undef SIMP_CLIENT_OFFSET

#endif
