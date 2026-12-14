#ifndef ASURA_GUIMENU_MENU_PAGE_H
#define ASURA_GUIMENU_MENU_PAGE_H

// Full menu screen holding elements and widgets.
#include "Asura_GUIMenu_Root.h"
#include "Asura_GUIMenu_ConsoleCmd.h"

class Asura_GUIMenu_Widget_Base;
class Asura_GUIMenu_Widget_Button;
class Asura_Bounding_Rectangle;

//-----------------------------------------------------------------------------
// Purpose: Menu page.
//-----------------------------------------------------------------------------
// Size, active and start-up widgets, back button and back menu, flags, console commands run on init / de-init,
// state and state timer, reference count.
class Asura_GUIMenu_Menu_Page : public Asura_GUIMenu_Root {
public:
    Asura_GUIMenu_Menu_Page();
    void ApplyFlagSettings();
    virtual ~Asura_GUIMenu_Menu_Page();
    virtual void Render(unsigned int uState);
    virtual void Update(float fElapsedTime);
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
    virtual unsigned int ProcessInputActivity(const Asura_GUIMenu_Input &xInput);
    virtual bool HandleMessage(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool ContainsPos(const Asura_Vector_2 &xPos) const;
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                     unsigned int uChunkVersion);
    virtual void ForceGenerateAllSubIDs();
    virtual void OutputGUIMenuIDInfo(const Asura_String &xOutputFileName);
    virtual bool Whisper(const Asura_Message_GUIMenu_Notify *pxNotify);
    virtual bool AddToThisContainer(Asura_GUIMenu_Root *pxObject);
protected:
    virtual float GetLongestAnimatorDuration(unsigned int uStateFlags) const;
public:
    // Page's own virtuals.
    virtual bool IsWidgetOnMenu(unsigned int uHashWidgetID);
    virtual Asura_GUIMenu_Dims GetDims() const;
    virtual void SetDims(float fWidth, float fHeight);
    virtual void SetDims(const Asura_GUIMenu_Dims &xDims);
    virtual void SetDims(const Asura_GUIMenu_Dims *pxDims);
    virtual Asura_Bounding_Rectangle GetBoundingRectangle() const;
    virtual void SetupDefaultElements();
protected:
    virtual bool OnInit(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage);

private:
    Asura_GUIMenu_Widget_Base *FindBestWidget() const;
    Asura_GUIMenu_Widget_Base *FindWidget(const unsigned int uHashWidgetID) const;
public:
    unsigned int GetBackMenuHash(bool bGetLocalOnly);
    void SetBackMenuHash(unsigned int uHashBackMenuID);
    void ClearBackMenuHash() { m_uHashBackMenuID = 0; }
    void SetStartupWidgetID(unsigned int uHashStartupWidgetID);
    void SetStartupOverrideWidgetID(unsigned int uHashStartupOverrideWidgetID);
    unsigned int GetMenuPageFlags() const;
    bool CanBackOutOfThisMenu() const;
    // Flag 4: page closes when backed out of.
    bool ShouldCloseMenuOnBackAction() const { return (m_uMenuPageFlags & 4) != 0; }
    void SetBackButton(Asura_GUIMenu_Widget_Button *pxButton);
    void ClearBackButton(Asura_GUIMenu_Widget_Button *pxButton);
    float GetTimeActive() const;
    unsigned int GetActiveWidgetHash() const { return m_uHashActiveWidget; }
    void IncRefCount() { m_uRefCount++; }
    void DecRefCount() { m_uRefCount--; }
    unsigned int GetRefCount() const { return m_uRefCount; }
    // Flag 0x40: game pauses while the page is active.
    bool ShouldPause() const { return (m_uMenuPageFlags & 0x40) != 0; }

protected:
    Asura_GUIMenu_Root *m_pxActiveWidget;        // 0x98
    unsigned int m_uHashActiveWidget;            // 0x9C
    unsigned int m_uHashStartupWidget;           // 0xA0
    unsigned int m_uStartupWidgetOverride;       // 0xA4
    Asura_GUIMenu_Widget_Button *m_pxBackButton; // 0xA8
    unsigned int m_uHashBackMenuID;              // 0xAC
    unsigned int m_uMenuPageFlags;               // 0xB0
public:
    Asura_GUIMenu_Dims m_xDims; // 0xB4
protected:
    Asura_GUIMenu_ConsoleCmd m_xOnInitCommand;   // 0xBC
    Asura_GUIMenu_ConsoleCmd m_xOnDeInitCommand; // 0xD4
public:
    unsigned int m_uState; // 0xEC
private:
    float m_fStateTimer;      // 0xF0
    unsigned int m_uRefCount; // 0xF4
};
// Layout checks
typedef char GUIMenuMenuPageSize[sizeof(Asura_GUIMenu_Menu_Page) == 0xf8 ? 1 : -1];
typedef char GUIMenuMenuPageState[(unsigned int)&((Asura_GUIMenu_Menu_Page *)0)->m_uState == 236 ? 1 : -1];

#endif
