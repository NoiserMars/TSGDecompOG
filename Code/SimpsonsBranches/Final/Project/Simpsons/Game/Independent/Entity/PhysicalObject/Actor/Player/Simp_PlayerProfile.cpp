// Player profile: name, completed levels and tutorials, collectables and cliches, level times, least deaths and
// unlocks.
// NOTE: the original is compiled with code generation deferred to the end of the file (-ipa file).
#include "Simp_PlayerProfile.h"

extern "C" void *memset(void *, int, unsigned);
extern unsigned Asura_PrintfToBfr(wchar_t *, const wchar_t *, unsigned, bool, ...);

#include "Simp_Menus.h"
#include "Simp_Settings.h"
#include "Simp_Homer_HUD.h"
#include "Simp_Marge_HUD.h"
#include "Simp_Bart_HUD.h"
#include "Simp_Lisa_HUD.h"
#include "Simp_Player_HUD.h"
#include "Asura_Sound_Event_System.h"
// Target time for each level, in seconds.
float g_fLevelTargetTime[16] = {
    300.0f, 600.0f, 600.0f, 600.0f, 900.0f, 900.0f, 600.0f, 600.0f,
    300.0f, 120.0f, 1800.0f, 1500.0f, 1200.0f, 900.0f, 1200.0f, 900.0f
};

void Simp_PlayerProfile::SetToDefault(unsigned playerNumber, bool) {
    m_uVersion = 8;
    m_bIsChanged = true;
    memset(m_aucHomer, 0, sizeof(m_aucHomer));
    memset(m_aucMarge, 0, sizeof(m_aucMarge));
    memset(m_aucBart, 0, sizeof(m_aucBart));
    memset(m_aucLisa, 0, sizeof(m_aucLisa));
    memset(m_aucCliche, 0, sizeof(m_aucCliche));
    memset(m_aucExtraCollection, 0, sizeof(m_aucExtraCollection));
    for (int i = 0; i < 17; ++i) m_iLeastDeaths[i] = -1;
    m_uLastLevel = 999;
    m_uLevelsComplete = 0;
    m_uTutorialsComplete = 0;
    m_uWiiMomentLevels = 0;
    Asura_PrintfToBfr(m_wszProfileName, L"Player %i", 16, true, playerNumber + 1);
    for (int i = 0; i < 17; ++i) m_fLevelBestTime[i] = 3600.0f;
    // NOTE: the current actual-time field is left untouched.
    Simp_Menus::UpdateInteriorUnlockedFlags();
}
void Simp_PlayerProfile::SetProfileName(const wchar_t *name) {
    Asura_PrintfToBfr(m_wszProfileName, L"%ls", 16, true, name);
    m_bIsChanged = true;
}

bool Simp_PlayerProfile::IsLevelComplete(unsigned level) const {
    if (level >= 32) return false;
    return (m_uLevelsComplete & (1U << level)) != 0;
}
unsigned Simp_PlayerProfile::GetLastCompletedLevel() const { return m_uLastLevel; }
void Simp_PlayerProfile::CompleteLevel(unsigned level) {
    if (level < 32) {
        m_uLevelsComplete |= 1U << level;
        m_uLastLevel = level;
        Simp_Menus::UpdateInteriorUnlockedFlags();
    }
}
unsigned Simp_PlayerProfile::GetLevelCompleteBitField() const { return m_uLevelsComplete; }
void Simp_PlayerProfile::CompleteTutorial(unsigned tutorial) {
    if (tutorial < 32) m_uTutorialsComplete |= 1U << tutorial;
}
unsigned Simp_PlayerProfile::GetTutorialCompleteBitField() const { return m_uTutorialsComplete; }
const unsigned char *Simp_PlayerProfile::GetClichesCollectedBitField() const { return m_aucCliche; }

bool Simp_PlayerProfile::IsBitSet(const unsigned char *bits, unsigned index, unsigned count) {
    if (index >= count) return false;
    return (bits[index >> 3] & (unsigned char)(1U << (index & 7))) != 0;
}
void Simp_PlayerProfile::SetBit(unsigned char *bits, unsigned index, unsigned count) {
    if (index < count) bits[index >> 3] |= (unsigned char)(1U << (index & 7));
}

float Simp_PlayerProfile::GetPercentageComplete() const {
    int levelsComplete = 0;
    int collectibles = 0;
    for (int i = 0; i < 16; ++i) if (IsLevelComplete(i)) ++levelsComplete;
    for (int i = 0; i < 72; ++i)
        if (IsBitSet(m_aucHomer, i, 72) && Simp_Homer_HUD::DoesCollectibleExistInGame(i)) ++collectibles;
    for (int i = 0; i < 32; ++i)
        if (IsBitSet(m_aucMarge, i, 32) && Simp_Marge_HUD::DoesCollectibleExistInGame(i)) ++collectibles;
    for (int i = 0; i < 80; ++i)
        if (IsBitSet(m_aucBart, i, 80) && Simp_Bart_HUD::DoesCollectibleExistInGame(i)) ++collectibles;
    for (int i = 0; i < 56; ++i)
        if (IsBitSet(m_aucLisa, i, 56) && Simp_Lisa_HUD::DoesCollectibleExistInGame(i)) ++collectibles;
    for (int i = 0; i < 40; ++i)
        if (IsBitSet(m_aucCliche, i, 40) && Simp_Player_HUD::IsClicheValid(i)) ++collectibles;
    if (IsBitSet(m_aucCliche, 31, 40)) ++collectibles;
    int validCollectibles = Simp_Homer_HUD::GetNumberOfValidCollectiblesInGame()
        + Simp_Marge_HUD::GetNumberOfValidCollectiblesInGame()
        + Simp_Bart_HUD::GetNumberOfValidCollectiblesInGame()
        + Simp_Lisa_HUD::GetNumberOfValidCollectiblesInGame() + 31;
    int challengesComplete = 0;
    int challenges = 0;
    for (unsigned level = 0; level < 16; ++level) {
        if (Simp_Settings::GetPlayerProfile(0)->GetLeastDeaths(level) == 0) ++challengesComplete;
        float best = Simp_Settings::GetPlayerProfile(0)->GetLevelBestTime(level);
        if (best < Simp_Settings::GetPlayerProfile(0)->GetLevelTargetTime(level)) ++challengesComplete;
        challenges += 2;
    }
    float percentage = (float)(45 * levelsComplete) / 16.0f;
    percentage += (float)(45 * collectibles) / (float)validCollectibles;
    percentage += (float)(10 * challengesComplete) / (float)challenges;
    return percentage;
}

void Simp_PlayerProfile::SetHomerCollected(unsigned index, bool display) {
    SetBit(m_aucHomer, index, 72);
    m_bIsChanged = true;
    if (display) Simp_Player_HUD::DisplayHomerCollectibleInterrupt();
}
void Simp_PlayerProfile::SetMargeCollected(unsigned index, bool display) {
    SetBit(m_aucMarge, index, 32);
    m_bIsChanged = true;
    if (display) Simp_Player_HUD::DisplayMargeCollectibleInterrupt();
}
void Simp_PlayerProfile::SetBartCollected(unsigned index, bool display) {
    SetBit(m_aucBart, index, 80);
    m_bIsChanged = true;
    if (display) Simp_Player_HUD::DisplayBartCollectibleInterrupt();
}
void Simp_PlayerProfile::SetLisaCollected(unsigned index, bool display) {
    SetBit(m_aucLisa, index, 56);
    m_bIsChanged = true;
    if (display) Simp_Player_HUD::DisplayLisaCollectibleInterrupt();
}
void Simp_PlayerProfile::SetClicheCollected(unsigned index, bool display) {
    bool wasCollected = IsBitSet(m_aucCliche, index, 40);
    SetBit(m_aucCliche, index, 40);
    m_bIsChanged = true;
    if (display && !wasCollected) {
        const Asura_Sound_Event *event =
            Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0x7f5afd75U, false);   // "hud_cliche_popup"
        if (event) Asura_Sound_Event_System::PlayEvent(event, 0, 0, 1.0f);
        Simp_Player_HUD::DisplayClicheInterrupt(index);
    }
}

void Simp_PlayerProfile::UnlockAll() {
    for (int level = 0; level < 16; ++level) {
        CompleteLevel(level);
        m_iLeastDeaths[level] = 0;
        m_fLevelBestTime[level] = 0.0f;
    }
    for (int i = 0; i < 72; ++i) SetHomerCollected(i, false);
    for (int i = 0; i < 32; ++i) SetMargeCollected(i, false);
    for (int i = 0; i < 80; ++i) SetBartCollected(i, false);
    for (int i = 0; i < 56; ++i) SetLisaCollected(i, false);
    for (int i = 0; i < 40; ++i) SetClicheCollected(i, false);
    for (int i = 0; i < 11; ++i) {
        SetBit(m_aucExtraCollection, i, 11);
        m_bIsChanged = true;
    }
    m_uWiiMomentLevels = ~0U;
}

void Simp_PlayerProfile::SetLevelActualTime(float fTime) {
    m_fLevelActualTime = fTime;
    int level = Simp_Menus::GetLevelNumberFromFileName(Simp_Settings::s_acLevelName);
    if (level < 16 && fTime < m_fLevelBestTime[level]) m_fLevelBestTime[level] = fTime;
}
float Simp_PlayerProfile::GetLevelBestTime() const {
    float time = 0.0f;
    int level = Simp_Menus::GetLevelNumberFromFileName(Simp_Settings::s_acLevelName);
    if (level < 16) time = m_fLevelBestTime[level];
    return time;
}
float Simp_PlayerProfile::GetLevelBestTime(unsigned level) const {
    float time = 0.0f;
    if (level < 16) time = m_fLevelBestTime[level];
    return time;
}
float Simp_PlayerProfile::GetLevelTargetTime() const {
    float time = 0.0f;
    int level = Simp_Menus::GetLevelNumberFromFileName(Simp_Settings::s_acLevelName);
    if (level < 16) time = g_fLevelTargetTime[level];
    return time;
}
float Simp_PlayerProfile::GetLevelTargetTime(unsigned level) const {
    float time = 0.0f;
    if (level < 16) time = g_fLevelTargetTime[level];
    return time;
}
void Simp_PlayerProfile::UnlockWiiMomentLevel(unsigned level) {
    m_uWiiMomentLevels |= 1U << level;
}
void Simp_PlayerProfile::SetLeastDeaths(int deaths) {
    int level = Simp_Menus::GetLevelNumberFromFileName(Simp_Settings::s_acLevelName);
    m_iLeastDeaths[level] = deaths;
}
int Simp_PlayerProfile::GetLeastDeaths() const {
    int level = Simp_Menus::GetLevelNumberFromFileName(Simp_Settings::s_acLevelName);
    return m_iLeastDeaths[level];
}
int Simp_PlayerProfile::GetLeastDeaths(unsigned level) const { return m_iLeastDeaths[level]; }



#include "Asura_MemoryManagement_System.h"
#include "Asura_StreamValueViews.h"
#include "Simp_HUD_HashPair.h"

typedef char PlayerProfileStartupVectorSize[sizeof(Asura_Vector_2) == 8 ? 1 : -1];

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
// Module phase step 5: the original header Simp_Platform_HUD_IDs.h (prototype decl lines 103-109) replaces this
// file's copy of its file statics. HashPair comes from Simp_HUD_HashPair.h, included above.
#include "Simp_Platform_HUD_IDs.h"
