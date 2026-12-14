#ifndef ASURA_GUIMENU_WIDGET_TEXTLISTBOX_H
#define ASURA_GUIMENU_WIDGET_TEXTLISTBOX_H

#include "Asura_GUIMenu_Widget_Base.h"
#include "Asura_GUIMenu_CommandManager.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_RGBA.h"

class Asura_GUIMenu_Element_Text;
class Asura_GUIMenu_Element_Image;
class Asura_Bounding_Rectangle;

// Scrolling list of text entries in one font, filled by a population function. Flashing decrement / increment
// icons, auto-repeating selection.
class Asura_GUIMenu_Widget_TextListBox : public Asura_GUIMenu_Widget_Base {
public:
    Asura_GUIMenu_Widget_TextListBox();
    virtual ~Asura_GUIMenu_Widget_TextListBox();
    virtual void Update(float fElapsedTime);
    virtual void Render(unsigned int uState);
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
    virtual unsigned int ProcessInputActivity(const Asura_GUIMenu_Input &xInput);
    virtual bool OnInit(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject, unsigned int uChunkVersion);
protected:
    virtual void SetupDefaultElements();
public:
    virtual void FocusOnSelected();
protected:
    void UpdateEntryObjectBounds();
private:
    bool HandleInputAutoRepeat(bool bButtonDown);
public:
    Asura_String GetFontName() const;
protected:
    // Population callback, adds one text entry to the list being populated (s_pxThis).
    static void AddTextElementCallback(const wchar_t *pwszTextString);
private:
    void AllocateEntryList(unsigned int uNewListSize, unsigned int uOldListSize);
    // Helpers the game always inlines.
    void DeAllocateEntryList();
protected:
    void ClearAllEntries();
    void AddTextElement(const wchar_t *pwszTextString);
private:
    void UpdateIcons();
    void UpdateFlashingElements();
public:
    void StartDecrementFlash();
    void StartIncrementFlash();
    void SetMaxAllowedEntries(unsigned int uMaxAllowedEntries);
    void SetMaxDisplayedEntries(unsigned int uMaxDisplayedEntries);
    void SetFontByName(const char *szFontName);
    void SetFontByName(const Asura_String &xFontName);
    void SetFlashColour(unsigned int uColour);
protected:
    void CheckAndClipObjectBounds(const Asura_Bounding_Rectangle &xOwnerRect, Asura_Bounding_Rectangle &xRect);
public:
    Asura_GUIMenu_Dims GetDims() const { return m_xDims; }
    void SetDims(float fWidth, float fHeight)
    {
        m_xDims.width = fWidth;
        m_xDims.height = fHeight;
    }

private:
    static Asura_GUIMenu_Widget_TextListBox *s_pxThis;                      // the list being populated

    float m_fElapsedTime;                                                    // 0xB0
    unsigned int m_uButtonRepeatPhase;                                       // 0xB4
    float m_fCurrentRepeatDelay;                                             // 0xB8
    float m_fInitialRepeatDelay;                                             // 0xBC
    float m_fSecondaryRepeatDelay;                                           // 0xC0
    Asura_GUIMenu_Element_Text *m_pxEntries;                                 // 0xC4
    Asura_Bounding_Rectangle *m_pxBoundingRects;                             // 0xC8
    Asura_GUIMenu_Element_Image *m_pxDecImage;                               // 0xCC
    Asura_GUIMenu_Element_Image *m_pxIncImage;                               // 0xD0
    Asura_RGBA m_xFlashColour;                                               // 0xD4
    float m_fDecFlashTimerCountdown;                                         // 0xE4
    float m_fIncFlashTimerCountdown;                                         // 0xE8
    float m_fFlashTimerStartVal;                                             // 0xEC
    unsigned int m_uEntryCount;                                              // 0xF0
public:
    Asura_GUIMenu_Dims m_xDims;                                              // 0xF4
private:
    unsigned int m_uSelectedIndex;                                           // 0xFC
    unsigned int m_uOldSelectedIndex;                                        // 0x100
    float m_fDisplayListOffsetY;                                             // 0x104
    float m_fDisplayTargetOffsetY;                                           // 0x108
    float m_fMoveDir;                                                        // 0x10C
    unsigned int m_uMaxAllowedEntries;                                       // 0x110
    unsigned int m_uMaxDisplayedEntries;                                     // 0x114
    float m_fEntryGapY;                                                      // 0x118
    Asura_String m_xFontName;                                                // 0x11C
    float m_fTextScrollRate;                                                 // 0x128
    unsigned int m_uTextRenderFlags;                                         // 0x12C
    bool m_bDirtyRect;                                                       // 0x130
    bool m_bFadeUp;                                                          // 0x131
    float m_fFadeAmount;                                                     // 0x134
    Asura_GUIMenu_CommandManager m_xCommandManager;                          // 0x138
    Asura_GUIMenu_ConsoleCmd m_xPopulationFunction;                          // 0x140
};
typedef char AsuraGUIMenuWidget_TextListBoxSize[sizeof(Asura_GUIMenu_Widget_TextListBox) == 344 ? 1 : -1];

#endif
