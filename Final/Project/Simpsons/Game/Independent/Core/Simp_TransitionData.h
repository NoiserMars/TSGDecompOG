#ifndef SIMP_TRANSITION_DATA_H
#define SIMP_TRANSITION_DATA_H

// Level transition carry-over: characters present, Homer's calories and gummi, each character's power, Bart's
// ammo, mob skins, level timer, death count (220 bytes).
// NOTE: the two arrays overlay the named fields so the ctor can clear them in two loops.
class Simp_TransitionData {
public:
    Simp_TransitionData()
    {
        m_uFlags = 0;
        for (int i = 0; i < 6; ++i) m_afPlayerResources[i] = 0.0f;
        for (int i = 0; i < 46; ++i) m_auPlayerInventory[i] = 0;
        m_fLevelTimer = 0.0f;
        m_uNumDeaths = 0;
    }
    void SaveData();
    void LoadData() const;

    union {
        unsigned int m_uFlags;
        struct {
            unsigned int m_bValid : 1;
            unsigned int m_bBart : 1;
            unsigned int m_bHomer : 1;
            unsigned int m_bLisa : 1;
            unsigned int m_bMarge : 1;
            unsigned int m_uUnused : 27;
        };
    };
    union {
        float m_afPlayerResources[6]; // 0x04..0x1B
        struct {
            float m_fHomerCalories;
            float m_fHomerGummi;
            float m_fBartPower;
            float m_fHomerPower;
            float m_fLisaPower;
            float m_fMargePower;
        };
    };
    union {
        unsigned int m_auPlayerInventory[46]; // 0x1C..0xD3
        struct {
            unsigned int m_auBartAmmo[38]; // 0x1C
            unsigned int m_xMobSkinHashes[8]; // 0xB4
        };
    };
    float m_fLevelTimer;   // 0xD4
    unsigned int m_uNumDeaths;   // 0xD8
};
typedef char TransitionDataSize[sizeof(Simp_TransitionData) == 220 ? 1 : -1];
// Layout checks
#define SIMP_TRANSITION_OFFSET(field, offset) \
    typedef char Transition_##field##_offset[(unsigned)&((Simp_TransitionData *)0)->field == offset ? 1 : -1]
SIMP_TRANSITION_OFFSET(m_uFlags, 0);
SIMP_TRANSITION_OFFSET(m_fHomerCalories, 4);
SIMP_TRANSITION_OFFSET(m_fHomerGummi, 8);
SIMP_TRANSITION_OFFSET(m_fBartPower, 12);
SIMP_TRANSITION_OFFSET(m_fHomerPower, 16);
SIMP_TRANSITION_OFFSET(m_fLisaPower, 20);
SIMP_TRANSITION_OFFSET(m_fMargePower, 24);
SIMP_TRANSITION_OFFSET(m_auBartAmmo, 28);
SIMP_TRANSITION_OFFSET(m_xMobSkinHashes, 180);
SIMP_TRANSITION_OFFSET(m_fLevelTimer, 212);
SIMP_TRANSITION_OFFSET(m_uNumDeaths, 216);
#undef SIMP_TRANSITION_OFFSET

#endif
