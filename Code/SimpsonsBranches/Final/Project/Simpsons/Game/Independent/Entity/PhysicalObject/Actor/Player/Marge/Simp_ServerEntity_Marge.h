#ifndef SIMP_SERVERENTITY_MARGE_H
#define SIMP_SERVERENTITY_MARGE_H

// Server-side Marge: her Maggie state and her mob.
#include "Simp_ServerEntity_Player.h"
#include "Simp_Marge_Enums.h"
#include "Asura_List.h"
class Simp_ServerActor_NPC;

//-----------------------------------------------------------------------------
// Purpose: Server-side Marge. Recruits nearby mobable NPCs, sends mob members at targets. Mob carries over
//          across level transitions. Deploying Maggie moves her to Marge's Maggie respawn point. Every server
//          Marge kept in s_xList.
//-----------------------------------------------------------------------------
class Simp_ServerEntity_Marge : public Simp_ServerEntity_Player {
public:
    Simp_ServerEntity_Marge(unsigned int uGuid);
    virtual ~Simp_ServerEntity_Marge();
    virtual void Update();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    // Saves the mob into a level-transition snapshot, and restores it from one (at most uMaxMobMembers members).
    bool HandleTransitionSave(unsigned int *, unsigned int) const;
    bool HandleTransitionLoad(const unsigned int *puMobsters, unsigned int uMaxMobMembers);
    static void AddConsoleCommands();
    // Activates and recruits every transitional mob member that isn't in the mob yet.
    bool ActivateTransitionalMobMembers();
    // Sends the nearest free mob member (or any member that takes the order) at a target.
    void IssueMobOrder(unsigned int uTargetGuid);
    // Recruits every mobable NPC within the recruit radius and in front of Marge.
    void IssueMobRecruit();
    unsigned int FindNearestAvailableMobMemberToTarget(unsigned int uTargetGuid);
    // Recruits an NPC (by guid) into Marge's mob.
    void ForceMobRecruit(unsigned int uNPCGuid);
    virtual void MakeClientUpdateMessage();
    virtual unsigned int GetPowerPickupPFX();

    // Every server Marge.
    static Asura_Hashed_List<Simp_ServerEntity_Marge> s_xList;
    static Asura_Hashed_List<Simp_ServerEntity_Marge> *GetList() { return &s_xList; }
    // Recruit radius (by mob upgrade level) and the recruit cone's angle.
    static float s_fMobRecruitRadius;
    static float s_fMobRecruitAngleInDegrees;
    // Console switch: activate the transitional mob members on the next update.
    static bool s_bActivateTransitionalMobMembers;
    // Maggie's state, Maggie's respawn point and the NPCs in Marge's mob.
    SIMP_MARGE_MAGGIE_STATE m_eMaggieState;                     // 0xE8
    unsigned int m_uMaggieStart;                                // 0xEC
    Asura_List<Simp_ServerActor_NPC> m_xMobList;                // 0xF0 the NPCs recruited into the mob
};
typedef char ServerMargeMobListOffset[(unsigned)&((Simp_ServerEntity_Marge *)0)->m_xMobList == 240 ? 1 : -1];

#endif
