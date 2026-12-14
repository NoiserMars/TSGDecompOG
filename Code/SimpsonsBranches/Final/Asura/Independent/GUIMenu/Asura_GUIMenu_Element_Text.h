#ifndef ASURA_GUIMENU_ELEMENT_TEXT_H
#define ASURA_GUIMENU_ELEMENT_TEXT_H

// Menu text element.
#include "Asura_GUIMenu_Element_Base.h"
class Asura_Bounding_Rectangle;
class Asura_GUIMenu_Animator;

// Draws text (set directly or by text ID and page) in a font with offsets, scale, render flags, line spacing and
// scrolling. The current state's modifiers and animators can change it.
class Asura_GUIMenu_Element_Text : public Asura_GUIMenu_Element_Base {
public:
    Asura_GUIMenu_Element_Text();
    virtual ~Asura_GUIMenu_Element_Text();
    virtual void Render(unsigned int uState);
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                     unsigned int uChunkVersion);
    virtual void Render(unsigned int uState, float fX0, float fY0, float fX1, float fY1);

    void SetText(const Asura_String &xText);
    void SetText(const wchar_t *pwszTextString);
    void ClearText();
    wchar_t *GetText() const;
    unsigned int GetTextID() const;
    void SetTextID(unsigned int uTextID);
    wchar_t *GetTextUsingTextID() const;
    void SetFontByName(const char *szFontName);
    int GetFontID() const;
    void SetTextRenderFlag(unsigned int uFlag, bool bSet);
private:
    void ApplyModifierChanges(unsigned int uStateToMatch, Asura_Bounding_Rectangle &xRect, float &fScrollRate,
                              float &fOffsetX, float &fOffsetY, float &fFontScale, unsigned int &uColour,
                              ASURA_TRANSLUCENCY_MODE &eTranslucencyMode, unsigned int &uRenderFlags,
                              const wchar_t **ppwszText, int &iFontID);
    void ApplyAnimatorChanges(Asura_GUIMenu_Animator *pxAnim, unsigned int uStateToMatch, Asura_Bounding_Rectangle &xRect,
                              float &fScrollRate, float &fOffsetX, float &fOffsetY, float &fFontScale,
                              unsigned int &uColour, ASURA_TRANSLUCENCY_MODE &eTranslucencyMode,
                              unsigned int &uRenderFlags, const wchar_t **ppwszText, int &iFontID);

    wchar_t *m_pwszText;                  // 0xA0
    unsigned int m_uMaxTextCharsInclNull; // 0xA4
    int m_iFontID;                        // 0xA8
public:
    Asura_String m_xFontName; // 0xAC
private:
    unsigned int m_uTextID; // 0xB8
public:
    unsigned int m_uTextPageHash; // 0xBC
private:
    float m_fOffsetX; // 0xC0
public:
    float m_fOffsetY; // 0xC4
private:
    float m_fFontScale; // 0xC8
public:
    unsigned int m_uTextRenderFlags; // 0xCC
    float m_fScrollRate;             // 0xD0
private:
    float m_fScrollOffset; // 0xD4
public:
    float m_fLineSpacing; // 0xD8
};
// Layout checks
typedef char GUIMenuElementTextSize[sizeof(Asura_GUIMenu_Element_Text) == 0xdc ? 1 : -1];
typedef char GUIMenuElementTextPageHash[(unsigned int)&((Asura_GUIMenu_Element_Text *)0)->m_uTextPageHash == 188 ? 1 : -1];
typedef char GUIMenuElementTextLineSpacing[(unsigned int)&((Asura_GUIMenu_Element_Text *)0)->m_fLineSpacing == 216 ? 1 : -1];

#endif
