#ifndef SIMP_CREDITS_SYSTEM_H
#define SIMP_CREDITS_SYSTEM_H

// One credits entry: a string from the credits text page, maybe several lines. Line prefixes: #n# = the entry's
// place in the list, #WII# = Wii only, - and + pick the text type. Stores its scroll pos and height.
class Simp_Credits_Line {
public:
    // Text types: body text, heading (+), title (++).
    enum TextType { TEXT_NORMAL, TEXT_HEADING, TEXT_TITLE, NUM_TEXT_TYPES };

    Simp_Credits_Line();
    void Render(float fScrollPos);
    // Measures the entry's lines.
    inline void CalculateHeight();
    // Space left above the entry.
    inline float GetSpacing() const;
    // Entry's string, or null if it has none.
    inline const wchar_t *GetText() const;

    unsigned int m_uTextHash;       // 0x00
    float m_fPos;                   // 0x04 where the entry starts in the scroll
    float m_fUnused;                // 0x08
    float m_fHeight;                // 0x0C
    int m_iSortIndex;               // 0x10 place its prefix asks for, or -1

    static float s_afScale[NUM_TEXT_TYPES];
    static float s_afLineSpacing[NUM_TEXT_TYPES];
    static unsigned int s_aeLineFormat[NUM_TEXT_TYPES];
    static unsigned int s_auColour[NUM_TEXT_TYPES];
    // Text page the credits come from.
    static unsigned int s_uTextPage;
};
typedef char SimpCreditsLineSize[sizeof(Simp_Credits_Line) == 20 ? 1 : -1];

// Scrolling credits. Loads lines from a text page, scrolls them (auto or manual, either direction), draws them.
class Simp_Credits_System {
public:
    static Simp_Credits_Line *s_paxCreditsData;     // the credit lines
    static unsigned int s_uNumCredits;
    static float s_fFirstPos;
    static float s_fLastPos;
    static float s_fEndPos;
    static bool s_bInitialised;
    static bool s_bBackwards;
    static bool s_bAutoScroll;
    static bool s_bAllPlatforms;
    static bool s_bSorted;
    static bool s_bSystemDisabled;
    static void Initialise();
    static void Shutdown();
    static void Start(unsigned int uTextPageHash);
    static void End();
    static void Update();
    static void Render();
    static void RefreshData();
};

#endif
