#ifndef SIMP_CLIENTENTITY_PLAYER_H
#define SIMP_CLIENTENTITY_PLAYER_H

#include "Simp_ClientEntity_Actor.h"
#include "Asura_HashedList.h"
#include "Simp_Player_Metrics.h"

class Asura_Vector_2;
class Simp_Player_ControlData;
class Simp_GameCamera;
class Simp_Generic_HUD;
class Simp_ThoughtBubble;

//-----------------------------------------------------------------------------
// Purpose: Client-side player character, base of client Bart, Homer, Lisa, Marge and Maggie. Controls ->
//          server commands (movement, jumps, punches, radial attack, berserk); target picking. Owns the
//          player's game camera, HUD and thought bubble; keeps the jump metrics.
//-----------------------------------------------------------------------------
class Simp_ClientEntity_Player : public Simp_ClientEntity_Actor {
public:
    Simp_ClientEntity_Player();
    virtual ~Simp_ClientEntity_Player();
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void InitialiseFromUpdateMsg(const Asura_Message *pxMsg);
    virtual void Render();
    virtual void TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation);
    virtual bool IsJumpPermitted() const;
    virtual void OnVisibilityChanged();
    virtual unsigned int GetSecondaryDialogueGuid();
    virtual void UpdateMotionAnims();
    virtual bool PreventPosing() const;
    virtual bool CanCurrentlyUseMoves() const;
    virtual bool GetHeadEuler(Asura_Euler_3 &xEuler) const;
    void SetupDefaultMoves();
    void PreventJump();
    void UpdateDDRCommandData();
    void UpdateMetrics();
    void UpdatePlayerCommandData(bool bUseTiltMovement);
    void SetPhysicsObjectAxisConstraint(int iConstraint);
    static Asura_Hashed_List<Simp_ClientEntity_Player> s_xList;
    // Metrics a player uses until its blueprint supplies its own.
    static Simp_Player_Metrics s_xDefaultPlayerMetrics;
    static void AddConsoleCommands();
    static Asura_Hashed_List<Simp_ClientEntity_Player> *GetList() { return &s_xList; }
    static const Simp_ClientEntity_Player *FindEntity(unsigned int uGuid);
    bool IsActive() const;
    // Jump and fall metrics.
    const Simp_Player_Metrics *GetMetrics() const;
    // Turns an angle towards a direction by at most the turn speed this frame. True while it hasn't reached it.
    bool ClampRotationSpeed(float &fEulerY, float fDirection, float fTurnSpeed, float *pfOrientDiff) const;
    // Stick movement as a world vector, plus the raw stick input and its speed (each optional).
    void GetInputMovement(Asura_Vector_3 *pxWorldDirection, Asura_Vector_2 *pxStickDirection, float *pfSpeed) const;
    // Steers the player in the air in a fixed direction (upwards when asked).
    void SetAirbourneControlOverride(Asura_Vector_2 xDirection, bool bJumpingUpAttractor);
    bool GetAirbourneControlOverride(Asura_Vector_2 *pxDirection) const;
    const Asura_Vector_3 &GetPlayerPosition() const;
    Simp_Player_ControlData *GetControlData() const;
    bool IsFullscreenChatCamActive() const;
    // True if a box at the offset from the player would touch the buddy. Offset is relative to the player's
    // orientation, or from the origin. Box is grown and raised by the given amounts.
    bool DoesBoxIntersectWithBuddy(const Asura_Vector_3 &xOffset, bool bRelative, float fGrow, float fRaise) const;
    // Holds off ledge grabs for a moment after letting go of a ledge.
    void PreventLedgeGrab();
    bool IsLedgeGrabPrevented() const { return m_fLedgeGrabPreventionTimer > 0.0f; }
    static bool GetChatCamHasCameraControl();
    // True if any player is in dance (DDR) mode.
    static bool IsAnyPlayerInDDRMode();
    void DetachCamera(const bool bDetach);
    // Starts a camera shake on every player's camera, from an entity or from a position.
    static void StartShakeForAllPlayers(float fAmplitude, float fFrequency, float fDuration, unsigned int uSourceGuid,
                                        float fMaxDist);
    static void StartShakeForAllPlayers(float fAmplitude, float fFrequency, float fDuration,
                                        const Asura_Vector_3 &xSourcePosition, float fMaxDist);
    Simp_GameCamera *GetGameCamera() const { return m_pxGameCamera; }
    bool IsInFixedCamera() const;
    // Direction the camera faces.
    Asura_Vector_3 GetCameraDirection() const;
    unsigned int GetOwnerGuid() const { return m_uOwnerGUID; }
    float GetYOrientation() const { return m_fOrientY; }
    unsigned int GetLockedGuid() const { return m_uLockedGuid; }
    float GetControlLookHorizontal() const { return m_fControlLookHorizontal; }
    float GetControlLookVertical() const { return m_fControlLookVertical; }
    bool GetHardLockCameraBehind() const { return m_bHardLockCameraBehind; }
    bool GetLockCameraBehind() const { return m_bLockCameraBehind; }
    float GetCameraPitchBias() const { return m_fCameraPitchBias; }
    // Point the camera looks at, and the orientation it follows.
    void GetLookAtPosition(Asura_Vector_3 &xLookAtPosition) const;
    const Asura_Matrix_3x3 &GetPlayerOrientation() const;
    // Free-fly debug speed.
    static float s_fFlySpeed;
    // Debug console switches.
    static bool s_bShowPlayerStats;
    static bool s_bShowAnims;
    static bool s_bShowAttachments;
    static bool s_bFlyPlayer;
    static bool s_bFlyPlayerWithoutCollisions;
    static bool s_bTeleportFriendlies;
    static bool s_bFlyCamera;
    static bool s_bInvisibleToAI;
    static bool s_bRenderFeetPos;
    // Server actor's allegiance while the player is invisible to the AI (-1 when it isn't).
    static int s_iStoredAllegiance;
    // Player in dance (DDR) mode, 999 for none.
    static unsigned int s_uCurrentDDRPlayer;
    void UpdateTargetGuid(bool bTargetPressed);
    void RenderFeetPos();
    void UpdateDynamics();
    void TeleportFriendlies();
    void AdjustTeleportDeltas(float &fDeltaX, float &fDeltaZ);
    void SetPhysicsObjectType(int iType, bool bPreserveVelocity);
    void SetInDDRMode(bool bInDDRMode);
    void UpdateLedgeGrabPrevention();
    void UpdateImmunityPFX();
    void UpdateChargingPFX();
    bool CanShowThoughtBubble();
    void UpdateJumpPrevention();
    virtual void SyncToBuddy();
    virtual Asura_Vector_3 GetFeetPos() const;
    virtual float GetHeightForCamera() const;
    virtual Asura_Animation *GetCurrentAnim();
    virtual unsigned int GetTargettingDamageTypes() const;
    virtual bool TargetOnCamera() const;
    virtual bool IsRequestingAttractor() const;
    virtual bool IsStrafing() const;
    virtual void UpdateCamera();
    virtual float GetTargetRange() const;
    virtual void UseExternalControlObject(bool bUse);
    virtual bool IsMeleeing() const;
    virtual bool CanSwitch() const;
    virtual void UpdateRenderingPosition();
    virtual bool IsPlayerPunch1Requested() const;
    virtual bool IsPlayerPunch2Requested() const;
    virtual bool IsPlayerPunch3Requested() const;
    virtual bool IsPlayerRadialAttackRequested() const;
    virtual bool IsRadialChargingRequested() const;
    virtual bool CanCharge() const;
    virtual bool IsRadialAttackAvailable() const;
    virtual bool IsBerserkRequested() const;
    virtual unsigned int GetFidgetHashID() const;
    virtual void ClearFidgetHash();
    virtual void HealthChanged(float fOldHealth);
    virtual void UpdateRadialAttack();
    virtual bool GetThoughtBubbleSourceScreenPosition(Asura_Vector_2 &xOutPosition, float &fDistanceFromCamera);
    virtual void UpdateThoughtBubble();
    virtual void UpdateCommandData() = 0;
    virtual void UpdateJumpRequest(const Simp_Player_ControlData *pxControlData);
    virtual void MakeCommandMessageForServer();
    virtual unsigned int GetImmunityPFX();
    virtual void AddActivePlayerCommands(unsigned int uPlayerGuid);
    virtual void RemoveActivePlayerCommands();

    unsigned int m_uActivePlayerCommandsGuid;  // 0xD8 player the console commands act on
    unsigned int m_uOwnerGUID;                 // 0xDC owning Simp_Player
    float m_fOrientY;                        // 0xE0
    bool m_bNeedToSetCamIdx;                 // 0xE4
    unsigned int m_uTargetGuid;              // 0xE8
    unsigned int m_uLockedGuid;              // 0xEC
    unsigned int m_uLastLockedGuid;          // 0xF0
    unsigned int m_auTargetList[10];         // 0xF4 candidate targets
    float m_afTargetAngleList[10];           // 0x11C
    float m_afTargetPitchList[10];           // 0x144
    float m_fTargetAngle;                    // 0x16C
    float m_fTargetPitch;                    // 0x170
    unsigned int m_uMeleeGuid;               // 0x174
    float m_fMeleeAngle;                     // 0x178
    float m_fTargetStateTimer;               // 0x17C
    float m_fLastTargetFlickTime;            // 0x180
private:
    // Zero while not charging, otherwise grows by game time each frame. Its thresholds start the two charge
    // sounds below.
    float m_fRadialChargeTime;               // 0x184
public:
    Asura_Vector_2 m_xRequestedAirVel;         // 0x188
    float m_fRequestedAirOrientY;             // 0x190
    float m_fControlSpeed;                    // 0x194
    float m_fControlOrientY;                  // 0x198
    Asura_Vector_2 m_xControlDirection;       // 0x19C
    Asura_Vector_3 m_xWorldspaceControlDir;   // 0x1A4
    float m_fControlLookHorizontal;           // 0x1B0
    float m_fControlLookVertical;             // 0x1B4
    Asura_Vector_2 m_xAirbourneControlOverride; // 0x1B8
    unsigned int m_uJumpCount;               // 0x1C0
private:
    int m_iThoughtBubbleTextureIndex;        // 0x1C4 thought bubble picture
public:
    Asura_Vector_2 m_xMovementStickDirection;   // 0x1C8
    float m_fLastJumpHeight;                 // 0x1D0
    float m_fLastInAirJumpHeight;            // 0x1D4
    Asura_Vector_3 m_xStartJumpPosition;     // 0x1D8
    float m_fLastJumpDistance;               // 0x1E4
    float m_fLastInAirJumpDistance;          // 0x1E8
    Asura_Vector_3 m_xStartInAirJumpPosition;   // 0x1EC
    Simp_GameCamera *m_pxGameCamera;         // 0x1F8
    float m_fCameraPitchBias;                // 0x1FC
    union {                                  // 0x200
        unsigned int m_uPlayerFlags;
        struct {
            unsigned int m_bDoneInitialUpdate:1, m_bAttractorRequested:1, m_bWasFlying:1,
                m_bAirbourneControlOverride:1, m_bMeleedCurrent:1, m_bLockCameraBehind:1, m_bIsInDDRMode:1,
                m_bJumpingUpAttractor:1, m_bPlayerPunch1Requested:1, m_bPlayerPunch2Requested:1,
                m_bPlayerPunch3Requested:1, m_bHardLockCameraBehind:1, m_bRadialAttackRequested:1,
                m_bRadialChargingRequested:1, m_bBerserkRequested:1, m_bUsingThoughtBubble:1,
                m_bShowThoughtBubble:1, m_bHasUpdated:1, m_bImmunityPFXAttached:1, m_bChargingPFXAttached:1,
                m_bDialogueAnimStarted:1, m_uUnusedPlayerFlags:11;
        };
    };
private:
    int m_iRadialChargeSoundHandle;          // 0x204 charging sound
    int m_iRadialChargedSoundHandle;         // 0x208 fully-charged sound
public:
    Simp_Player_Metrics m_xMetrics;          // 0x20C
    Simp_Generic_HUD *m_pxHUD;               // 0x2B4
    float m_fPower;                          // 0x2B8
    unsigned int m_uUseTargetGuid;           // 0x2BC actor the player will use, 999 for none. Sent to the server
private:
    float m_fLedgeGrabPreventionTimer;       // 0x2C0 countdown, no ledge grab while it runs
    float m_fJumpPreventionTimer;            // 0x2C4 countdown, no jump while it runs
public:
    Simp_ThoughtBubble *m_pxThoughtBubble;   // 0x2C8
};

// Layout checks
#define SIMP_PLAYER_OFFSET(field, offset) \
    typedef char PlayerOffset_##field[(unsigned)&((Simp_ClientEntity_Player *)0)->field == offset ? 1 : -1]
SIMP_PLAYER_OFFSET(m_uActivePlayerCommandsGuid, 216);
SIMP_PLAYER_OFFSET(m_uOwnerGUID, 220);
SIMP_PLAYER_OFFSET(m_fOrientY, 224);
SIMP_PLAYER_OFFSET(m_pxGameCamera, 504);
SIMP_PLAYER_OFFSET(m_xRequestedAirVel, 392);
SIMP_PLAYER_OFFSET(m_fRequestedAirOrientY, 400);
SIMP_PLAYER_OFFSET(m_fControlSpeed, 404);
SIMP_PLAYER_OFFSET(m_fControlOrientY, 408);
SIMP_PLAYER_OFFSET(m_xControlDirection, 412);
SIMP_PLAYER_OFFSET(m_xWorldspaceControlDir, 420);
SIMP_PLAYER_OFFSET(m_fControlLookHorizontal, 432);
SIMP_PLAYER_OFFSET(m_fControlLookVertical, 436);
SIMP_PLAYER_OFFSET(m_xAirbourneControlOverride, 440);
SIMP_PLAYER_OFFSET(m_fPower, 696);
SIMP_PLAYER_OFFSET(m_uUseTargetGuid, 700);
SIMP_PLAYER_OFFSET(m_bNeedToSetCamIdx, 228);
SIMP_PLAYER_OFFSET(m_fLastTargetFlickTime, 384);
SIMP_PLAYER_OFFSET(m_uJumpCount, 448);
SIMP_PLAYER_OFFSET(m_xMovementStickDirection, 456);
SIMP_PLAYER_OFFSET(m_xStartInAirJumpPosition, 492);
SIMP_PLAYER_OFFSET(m_fCameraPitchBias, 508);
SIMP_PLAYER_OFFSET(m_uPlayerFlags, 512);
SIMP_PLAYER_OFFSET(m_xMetrics, 524);
SIMP_PLAYER_OFFSET(m_pxHUD, 692);
SIMP_PLAYER_OFFSET(m_pxThoughtBubble, 712);
#undef SIMP_PLAYER_OFFSET

// Finds a client player by its entity GUID.
inline const Simp_ClientEntity_Player *Simp_ClientEntity_Player::FindEntity(unsigned int guid)
{
    return FindAttractorParent(s_xList, guid);
}

#endif
