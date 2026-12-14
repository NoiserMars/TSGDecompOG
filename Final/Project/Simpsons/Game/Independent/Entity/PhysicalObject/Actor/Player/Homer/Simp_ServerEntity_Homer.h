#ifndef SIMP_SERVERENTITY_HOMER_H
#define SIMP_SERVERENTITY_HOMER_H

// Server-side Homer.
#include "Simp_ServerEntity_Player.h"
#include "Simp_Homer_Enums.h"

//-----------------------------------------------------------------------------
// Purpose: Server-side Homer. Ball state, calories, Helium Homer and Gummi Homer levels, Homerball console
// controls. Damage in a ball form drains the ball, not Homer's health; ball forms end when their level runs
// out.
//-----------------------------------------------------------------------------
class Simp_ServerEntity_Homer : public Simp_ServerEntity_Player {
public:
    Simp_ServerEntity_Homer(unsigned int uGuid);
    virtual ~Simp_ServerEntity_Homer();
    virtual void Update();
    static void AddConsoleCommands();
    virtual void MakeClientUpdateMessage();
    // Console controls that set the Homerball options on every Homer.
    static void SetHomerballToggleControlForAllHomers(int iControl);
    static void SetHomerballSpeedControlForAllHomers(int iControl);
    static void SetHomerballCalorieControlForAllHomers(int iControl);
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void TakeDamageByMessage(const Simp_Msg_Damage *pxMessage);
    // Adds calories (uType 0) or gummi calories (uType 1), at most 1000.
    void AddCalories(float fCalories, unsigned int uType);
    void ChangeBallState(SIMP_HOMER_STATE eState, bool bCheck);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual Asura_Vector_3 GetVTPosition() const;
    virtual void MakeDeadByMessage(const Simp_Msg_Damage *pxMessage);
    virtual bool CanStoreRespawnLocation(bool bDoLOSTest);
    virtual unsigned int GetPowerPickupPFX();
    virtual bool CanRevive() const;
    virtual void HandleHideForCutscene(bool bHide);
    virtual bool ShouldDisplayImmunityPFX();
    virtual unsigned int ChooseDamageFlinchMove(const Simp_Msg_Damage *pxMessage);

    // Current form: the Homerball (plain or fire), Helium Homer, either of those, or Gummi Homer.
    bool IsFatBall() const { return m_eBallState == SIMP_HOMER_FAT_BALL || m_eBallState == SIMP_HOMER_FIRE_BALL; }
    bool IsHeliumBall() const { return m_eBallState == SIMP_HOMER_HELIUM_BALL; }
    bool IsInBall() const { return IsFatBall() || IsHeliumBall(); }
    bool IsGummi() const { return m_eBallState == SIMP_HOMER_GUMMI; }

    static Asura_Hashed_List<Simp_ServerEntity_Homer> s_xList;
    // Every server Homer.
    static Asura_Hashed_List<Simp_ServerEntity_Homer> *GetList() { return &s_xList; }
    // Finds a server Homer by his entity GUID.
    static Simp_ServerEntity_Homer *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
    // Console switches so the calorie, gummi calorie and helium levels never run out.
    static bool s_bUnlimitedCalories;
    static bool s_bUnlimitedGummiCalories;
    static bool s_bUnlimitedHelium;
    // Keeps the calorie level in its range.
    void ClampCalories();
    void SetHelium(float fHelium) { m_fHelium = fHelium; }
    float GetHelium() const { return m_fHelium; }
    union {
        unsigned int m_uHomerFlags;   // 0xE8 the requests and dialogue-played flags
        struct {
            unsigned int m_bHomerballRequested : 1;
            unsigned int m_bHeliumRequested : 1;
            unsigned int m_bGummiRequested : 1;
            unsigned int m_bInitialHomerballDialoguePlayed : 1;
            unsigned int m_bInitialHeliumballDialoguePlayed : 1;
            unsigned int m_bLowCaloriesDialoguePlayed : 1;
            unsigned int m_bHomerUnusedBits : 26;
        };
    };
    SIMP_HOMER_STATE m_eBallState;          // 0xEC the current ball state
    float m_fHomerCalories;
    float m_fHelium;
    float m_fGummi;                         // 0xF8
    int m_iHomerballToggleControl;
    int m_iHomerballSpeedControl;
    int m_iHomerballCalorieControl;         // 0x104
    // Where the new ball form is placed when Homer changes form (moved clear of the ground).
    Asura_Vector_3 m_xBallPosition;         // 0x108
};
// Layout checks. Homer's own part starts at 0xE8, where the server player ends.
typedef char ServerHomerFlagsOffset[(unsigned)&((Simp_ServerEntity_Homer *)0)->m_uHomerFlags == 0xe8 ? 1 : -1];
typedef char ServerHomerCalorieControlOffset[(unsigned)&((Simp_ServerEntity_Homer *)0)->m_iHomerballCalorieControl == 0x104 ? 1 : -1];
typedef char ServerHomerBallPositionOffset[(unsigned)&((Simp_ServerEntity_Homer *)0)->m_xBallPosition == 0x108 ? 1 : -1];

#endif
