#ifndef ASURA_GUIMENU_WIDGET_BASE_H
#define ASURA_GUIMENU_WIDGET_BASE_H

#include "Asura_GUIMenu_Root.h"

enum Asura_GUIMenu_Widget_State {
    ASURA_GUIMENU_WIDGET_STATE_DEFAULT = 2,
    ASURA_GUIMENU_WIDGET_STATE_DISABLED = 1,
    ASURA_GUIMENU_WIDGET_STATE_CLICKED = 4,
    ASURA_GUIMENU_WIDGET_STATE_ROLL_ON = 8,
    ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF = 16,
    ASURA_GUIMENU_WIDGET_STATE_HILIGHTED = 32,
    ASURA_GUIMENU_WIDGET_STATE_EDITING = 1024
};

enum Asura_GUIMenu_Navigation_Exit {
    ASURA_GUIMENU_UI_NAV_EXIT_LEFT = 0,
    ASURA_GUIMENU_UI_NAV_EXIT_RIGHT = 1,
    ASURA_GUIMENU_UI_NAV_EXIT_UP = 2,
    ASURA_GUIMENU_UI_NAV_EXIT_DOWN = 3,
    ASURA_GUIMENU_UI_NAV_EXIT_MAX = 4
};

//-----------------------------------------------------------------------------
// Purpose: Base of every selectable menu widget.
//-----------------------------------------------------------------------------
// Adds selection / focus state, the current widget state, and the IDs of the widgets reached by navigating left,
// right, up and down. Notification hooks (init, data change and request, click, roll in / out, enable) are for
// derived widgets to override; the defaults do nothing.
class Asura_GUIMenu_Widget_Base : public Asura_GUIMenu_Root {
public:
    Asura_GUIMenu_Widget_Base();
    virtual ~Asura_GUIMenu_Widget_Base();
    bool IsSelectable() const { return m_bSelectable && m_bCanBeSelectable; }
    virtual void Update(float fDelta);
    virtual void Render(unsigned int uState);
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
protected:
    unsigned int ProcessNavigationInput(unsigned int uButtonPresses);
public:
    virtual unsigned int ProcessInputActivity(const Asura_GUIMenu_Input &xInput);
    virtual void SetHiddenByConditionVar(bool bTF);
    virtual bool HandleMessage(const Asura_Message_GUIMenu_Notify *pxMessage);
    unsigned int GetNavExitID(Asura_GUIMenu_Navigation_Exit eExit) const;
private:
    unsigned int GetNavExitID_Internal(Asura_GUIMenu_Navigation_Exit uExit, unsigned int *puHashIds,
                                       unsigned int uCount) const;
public:
    virtual Asura_GUIMenu_Root *FindSelectableWidgetAtPos(const Asura_Vector_2 &xPos);
    virtual bool Whisper(const Asura_Message_GUIMenu_Notify *pxNotify);
    virtual bool OnInit(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage) = 0;
    virtual bool OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage) { return false; }
    virtual bool OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage) { return false; }
    virtual bool OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage) { return false; }
    virtual bool OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage) { return false; }
    virtual bool OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage) { return false; }
    virtual bool OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage) { return false; }
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent, unsigned int uChunkVersion);
protected:
    virtual void SetupDefaultElements() = 0;

private:
    bool m_bSelectable;                                     // 0x98
public:
    bool m_bCanBeSelectable;                                // 0x99
    bool m_bCursorOver;                                     // 0x9A pointer is over the widget
private:
    bool m_bIsFocusedObject;                                // 0x9B
public:
    Asura_GUIMenu_Widget_State m_uCurrentState;             // 0x9C
private:
    unsigned int m_auHashNavID[ASURA_GUIMENU_UI_NAV_EXIT_MAX];   // 0xA0 widget reached through each navigation exit
};
typedef char AsuraGUIMenuWidgetBaseSize[sizeof(Asura_GUIMenu_Widget_Base) == 176 ? 1 : -1];

#endif
