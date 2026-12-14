#ifndef SIMP_PLAYER_PROFILE_H
#define SIMP_PLAYER_PROFILE_H

// A player's save profile. Name, levels and tutorials completed, level times and least deaths, unlocked Wii
// moments, and the collectibles and cliches found (kept as bit fields).
class Simp_PlayerProfile {
public:
    Simp_PlayerProfile() {}
    void SetToDefault(unsigned playerNumber, bool);
    void SetProfileName(const wchar_t *name);
    bool IsLevelComplete(unsigned level) const;
    unsigned GetLastCompletedLevel() const;
    void CompleteLevel(unsigned level);
    unsigned GetLevelCompleteBitField() const;
    void CompleteTutorial(unsigned tutorial);
    unsigned GetTutorialCompleteBitField() const;
    const unsigned char *GetClichesCollectedBitField() const;
    static bool IsBitSet(const unsigned char *bits, unsigned index, unsigned count);
    static void SetBit(unsigned char *bits, unsigned index, unsigned count);
    float GetPercentageComplete() const;
    void SetHomerCollected(unsigned index, bool display);
    void SetMargeCollected(unsigned index, bool display);
    void SetBartCollected(unsigned index, bool display);
    void SetLisaCollected(unsigned index, bool display);
    void SetClicheCollected(unsigned index, bool display);
    void UnlockAll();
    void SetLevelActualTime(float fTime);
    float GetLevelActualTime() const { return m_fLevelActualTime; }
    float GetLevelBestTime() const;
    float GetLevelBestTime(unsigned level) const;
    float GetLevelTargetTime() const;
    float GetLevelTargetTime(unsigned level) const;
    void UnlockWiiMomentLevel(unsigned level);
    void SetLeastDeaths(int deaths);
    int GetLeastDeaths() const;
    int GetLeastDeaths(unsigned level) const;

    unsigned m_uVersion;                        // 0x00
    bool m_bIsChanged;                          // 0x04
    wchar_t m_wszProfileName[16];               // 0x06
    unsigned m_uLevelsComplete, m_uTutorialsComplete, m_uLastLevel;     // 0x28
    float m_fLevelActualTime;                   // 0x34
    float m_fLevelBestTime[17];                 // 0x38
    int m_iLeastDeaths[17];                     // 0x7C
    unsigned m_uWiiMomentLevels;                // 0xC0 unlocked Wii moment levels
    unsigned char m_aucHomer[9], m_aucMarge[4], m_aucBart[10], m_aucLisa[7];   // 0xC4 collectibles found
    unsigned char m_aucCliche[5];               // 0xE2 cliches found
    unsigned char m_aucExtraCollection[2];      // 0xE7
};

// Layout checks
#if defined(__GNUC__)
#define PROFILE_OFFSET_CHECK(name, member, offset) \
    typedef char name[__builtin_offsetof(Simp_PlayerProfile, member) == offset ? 1 : -1]
#else
#define PROFILE_OFFSET_CHECK(name, member, offset) \
    typedef char name[(unsigned)&((Simp_PlayerProfile *)0)->member == offset ? 1 : -1]
#endif
typedef char ProfileRetailSize[sizeof(Simp_PlayerProfile) == 236 ? 1 : -1];
PROFILE_OFFSET_CHECK(ProfileNameOffset, m_wszProfileName, 6);
PROFILE_OFFSET_CHECK(ProfileLevelsOffset, m_uLevelsComplete, 40);
PROFILE_OFFSET_CHECK(ProfileTutorialsOffset, m_uTutorialsComplete, 44);
PROFILE_OFFSET_CHECK(ProfileLastLevelOffset, m_uLastLevel, 48);
PROFILE_OFFSET_CHECK(ProfileActualTimeOffset, m_fLevelActualTime, 52);
PROFILE_OFFSET_CHECK(ProfileBestTimeOffset, m_fLevelBestTime, 56);
PROFILE_OFFSET_CHECK(ProfileDeathsOffset, m_iLeastDeaths, 124);
PROFILE_OFFSET_CHECK(ProfileMomentOffset, m_uWiiMomentLevels, 192);
PROFILE_OFFSET_CHECK(ProfileHomerOffset, m_aucHomer, 196);
PROFILE_OFFSET_CHECK(ProfileMargeOffset, m_aucMarge, 205);
PROFILE_OFFSET_CHECK(ProfileBartOffset, m_aucBart, 209);
PROFILE_OFFSET_CHECK(ProfileLisaOffset, m_aucLisa, 219);
PROFILE_OFFSET_CHECK(ProfileClicheOffset, m_aucCliche, 226);
PROFILE_OFFSET_CHECK(ProfileExtraOffset, m_aucExtraCollection, 231);
#undef PROFILE_OFFSET_CHECK

#endif
