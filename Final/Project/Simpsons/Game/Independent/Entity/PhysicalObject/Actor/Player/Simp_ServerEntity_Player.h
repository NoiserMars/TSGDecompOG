#ifndef SIMP_SERVERENTITY_PLAYER_H
#define SIMP_SERVERENTITY_PLAYER_H

// Shared server player. What every player-controlled Simpson has in common (owner, respawn point, immunity,
// metrics, berserk mode, power), plus the player lookups.
#include "Axon_ActorViews.h"

class Simp_Player_Metrics;
class Simp_ServerEntity_StartPoint;
class Simp_ClientEntity_Player_CommandMessage;
class Simp_ServerActor_NPC;

//-----------------------------------------------------------------------------
// Purpose: Server side of a player-controlled Simpson. Damage, power, immunity, power-up effects. Player
// lookups by owner, meta guid or network player. Every player kept in s_xList.
//-----------------------------------------------------------------------------
class Simp_ServerEntity_Player : public Simp_ServerEntity_Actor {
public:
    static void UpdatePlayerSwitch();
    // Creates a player from its chunk. The classification says which Simpson.
    static void CreateFromChunkBuffer(unsigned int uGuid, unsigned short usClassification, const char *&pcChunkBfr);
    static void AddConsoleCommands();
    // How long the screen takes to fade out when the player dies.
    static float GetFadeOutTime();
    // How long the screen takes to fade back in.
    static float GetFadeInTime();
    static Simp_ServerEntity_Player *FindPlayerControlledBy(unsigned int uOwnerGUID);
    static Simp_ServerEntity_Player *FindPlayerForMetaGUID(unsigned int uMetaGuid);
    static void CreateAtStartPoint(const Simp_ServerEntity_StartPoint *pxStartPoint);
    bool SetUnderHumanControl(unsigned int uNewOwnerGUID, const Simp_ServerEntity_Player *pxPreviousPlayerActor,
                              bool bMatchToBuddy);
    // Looks up a player by its guid.
    static Simp_ServerEntity_Player *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
    void SetRespawnGuid(unsigned int uRespawnGuid) { m_uRespawnGuid = uRespawnGuid; }
    Simp_ServerEntity_Player(unsigned int uGuid);
    virtual ~Simp_ServerEntity_Player();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxMessage);
    virtual void TakeDamageByMessage(const Simp_Msg_Damage *pxMessage);
    virtual void Update();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsFilledFromChunkBuffer() const;
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&);
    virtual void MakeClientUpdateMessage();
    virtual void InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint);
    virtual void TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation, bool bInformClients);
    virtual void SetActive(const bool bActive, const bool bForce);
    virtual void UsePower(const float fPower);
    virtual bool IsBerserk() const { return m_bBerserkModeActive; }
    // The player's own new virtual functions.
    virtual bool IsChunkBufferServerOnly() const;
    virtual void TriggerPowerUp();
    virtual void RefreshFromUpgrades();
    virtual bool IsImmune();
    virtual bool ShouldDisplayImmunityPFX();
    virtual bool IsImmunityRunningOut();
    virtual void AddPower(const float fPower);
    virtual void PlayPowerPickupPFX();
    virtual unsigned int GetPowerPickupPFX();
    virtual Asura_Vector_3 GetRumblerPosition();
    // Handles a command message from the client, and the health below which the low-health dialogue plays.
    void HandlePlayerCommandMessage(const Simp_ClientEntity_Player_CommandMessage *pxMessage);
    // The buddies playing this player's Simpson and the other Simpson.
    static void FindBuddyPointers(const Simp_ServerEntity_Player *pxPlayer, Simp_ServerActor_NPC **ppxSameBuddy,
                                  Simp_ServerActor_NPC **ppxOtherBuddy);
    // Starts the switch from one player to the other, and ends it.
    static void BeginPlayerSwitch(const Simp_ServerEntity_Player *pxFrom, const Simp_ServerEntity_Player *pxTo);
    static inline void CancelPlayerSwitch();
    float GetMaxHealthPoints();
    void SetMobToFollowActor(unsigned int uGuid) const;
    void RequestBerserk();
    // Takes over the state of the buddy playing this player's Simpson.
    void SyncFromBuddy();
    // Tuning: immunity power-up duration and effect thresholds, berserk mode's min power and drain.
    static float s_fImmuneDuration;
    static bool s_bImmuneToDamage;
    static float s_fImmunityEffectDisplayThreshold;
    static float s_fImmunityRunningOutThreshold;
    static float s_fBerserkMinPowerPercentage;
    static float s_fBerserkPowerCountdownRate;
    // The two players of a switch in progress (999 when none).
    static unsigned int s_uSwitchFromGuid;
    static unsigned int s_uSwitchToGuid;
    static float s_fDialogueLowHealthWarning;
    static int s_ePlayerSwitchState;
    static bool s_bFullPower;
    static Asura_Hashed_List<Simp_ServerEntity_Player> s_xList;
    // Every server player.
    static Asura_Hashed_List<Simp_ServerEntity_Player> *GetList() { return &s_xList; }
    static Simp_ServerEntity_Player *FindPlayerForNewNetworkPlayerGUID(unsigned int uNetworkPlayerGUID, bool bLoading);
    // The last character type of each player, cleared on a level transition.
    static unsigned int s_uPlayer0LastCharacterType;
    static unsigned int s_uPlayer1LastCharacterType;

    unsigned int m_uOwnerGUID;   // 0xCC the controller that owns this player
    unsigned int m_uRespawnGuid;   // 0xD0 the respawn point
    float m_fImmunityTimer;   // 0xD4
    unsigned int m_uUsableSimpsonNeeded;   // 0xD8 the Simpson a nearby usable object needs
    Simp_Player_Metrics *m_pxMetrics;   // 0xDC
    union {
        unsigned int m_uServerEntityPlayerFlags;   // 0xE0
        struct {
            unsigned int m_bDialogueLowHealthCanPlay:1, m_bDialogueLowHealthEnabled:1, m_bBerserkModeActive:1,
                m_bSpareFlags:29;
        };
    };
    float m_fPower;   // 0xE4
};

// Layout checks
#define SIMP_SERVER_PLAYER_OFFSET(field, offset) \
    typedef char ServerPlayerOffset_##field[(unsigned)&((Simp_ServerEntity_Player *)0)->field == offset ? 1 : -1]
SIMP_SERVER_PLAYER_OFFSET(m_uOwnerGUID, 204);
SIMP_SERVER_PLAYER_OFFSET(m_uRespawnGuid, 208);
SIMP_SERVER_PLAYER_OFFSET(m_fImmunityTimer, 212);
SIMP_SERVER_PLAYER_OFFSET(m_uUsableSimpsonNeeded, 216);
SIMP_SERVER_PLAYER_OFFSET(m_pxMetrics, 220);
SIMP_SERVER_PLAYER_OFFSET(m_uServerEntityPlayerFlags, 224);
SIMP_SERVER_PLAYER_OFFSET(m_fPower, 228);
#undef SIMP_SERVER_PLAYER_OFFSET

#endif
