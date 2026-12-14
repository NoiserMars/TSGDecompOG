#ifndef ASURA_GUIMENU_ELEMENT_STATUSTEXT_H
#define ASURA_GUIMENU_ELEMENT_STATUSTEXT_H

// Status text: picks an entry from a list by comparing a console variable's value with each entry's display
// condition.
#include "Asura_GUIMenu_Element_Base.h"
#include "Asura_GUIMenu_ConsoleVar.h"
#include "Asura_RGBA.h"

class Asura_Bounding_Rectangle;

// Status-text entry: display condition, text page and ID, colour.
class Asura_GUIMenu_StatusText_Info {
public:
    Asura_GUIMenu_Display_Condition_Params m_xDisplayParams;                  // 0x00
    unsigned int m_uTextPage;                                                 // 0x08
    unsigned int m_uTextID;                                                   // 0x0C
    Asura_RGBA m_xColour;                                                     // 0x10
};
typedef char AsuraGUIMenuStatusTextInfoSize[sizeof(Asura_GUIMenu_StatusText_Info) == 32 ? 1 : -1];

// Shows the text of the entry whose condition the console variable's current value meets, in its font, scale, offset
// and colour.
class Asura_GUIMenu_Element_StatusText : public Asura_GUIMenu_Element_Base {
public:
    Asura_GUIMenu_Element_StatusText();
    virtual ~Asura_GUIMenu_Element_StatusText();
    virtual void Render(unsigned int uState);
    virtual void Update(float fElapsedTime);
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent, unsigned int uChunkVersion);
    virtual void Render(unsigned int uState, float fX0, float fY0, float fX1, float fY1);
private:
    void ApplyModifierChanges(unsigned int uStateToMatch, Asura_Bounding_Rectangle &xRect, float &fOffsetX, float &fOffsetY,
                              float &fFontScale, unsigned int &uColour, ASURA_TRANSLUCENCY_MODE &eTranslucencyMode,
                              unsigned int &uRenderFlags, const wchar_t **ppwszText, int &iFontID);
    void ApplyAnimatorChanges(Asura_GUIMenu_Animator *pxAnim, unsigned int uStateToMatch, Asura_Bounding_Rectangle &xRect, float &fOffsetX, float &fOffsetY, float &fFontScale,
                              unsigned int &uColour, ASURA_TRANSLUCENCY_MODE &eTranslucencyMode, unsigned int &uRenderFlags, const wchar_t **ppwszText, int &iFontID);
public:
    // Defined inline in Asura_GUIMenu_Element_StatusText.cpp.
    bool IsStatusConditionMet(Asura_GUIMenu_Display_Condition eCondition, int iThreshold, int iValue);
    void SetFontByName(const Asura_String &xFontName);
    void SetFontScale(float fFontScale);
    float GetFontScale() const;
    unsigned int GetTextRenderFlags() const;
    void SetTextRenderFlags(unsigned int uFlags);
    void AddTextInfo(unsigned int uTextPage, unsigned int uTextID, Asura_GUIMenu_Display_Condition eCondition,
                     int iDisplayThreshold, Asura_RGBA &xColour);
    unsigned int GetTextEntryCount() const;
    Asura_GUIMenu_StatusText_Info *GetTextEntry(unsigned int uIndex) const;
private:
    void AllocateStatusTextArraySpace(unsigned int uMaxStatusTextCount);
    void ExpandStatusTextArraySpace();

protected:
    Asura_GUIMenu_ConsoleVar m_xConsoleVar;                                  // 0xA0
    int m_iCurrentConsoleVarValue;                                           // 0xB0
private:
    int m_iFontID;                                                           // 0xB4
public:
    Asura_String m_xFontName;                                                // 0xB8
private:
    float m_fOffsetX;                                                        // 0xC4
    float m_fOffsetY;                                                        // 0xC8
    float m_fFontScale;                                                      // 0xCC
    unsigned int m_uTextRenderFlags;                                         // 0xD0
    unsigned int m_uTextInfoEntryCount;                                      // 0xD4
    unsigned int m_uMaxTextInfoEntryCount;                                   // 0xD8
    Asura_GUIMenu_StatusText_Info *m_pxTextInfoEntries;                      // 0xDC
    unsigned int m_uActiveTextPage;                                          // 0xE0
    unsigned int m_uActiveTextHash;                                          // 0xE4
    Asura_RGBA m_xActiveTextColour;                                          // 0xE8
};
typedef char AsuraGUIMenuElement_StatusTextSize[sizeof(Asura_GUIMenu_Element_StatusText) == 248 ? 1 : -1];

#endif
