#ifndef ASURA_GUIMENU_WIDGET_CHECKBOX_H
#define ASURA_GUIMENU_WIDGET_CHECKBOX_H

#include "Asura_GUIMenu_Widget_Base.h"
#include "Asura_GUIMenu_ConsoleVar.h"

// On / off menu widget, optionally tied to a console variable.
class Asura_GUIMenu_Widget_CheckBox : public Asura_GUIMenu_Widget_Base {
public:
    Asura_GUIMenu_Widget_CheckBox();
    virtual ~Asura_GUIMenu_Widget_CheckBox();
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
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent, unsigned int uChunkVersion);
protected:
    virtual void SetupDefaultElements();

private:
    bool m_bIsOn;                                                            // 0xB0
    Asura_GUIMenu_ConsoleVar m_xConsoleVar;                                  // 0xB4
    unsigned int m_uCheckboxFlags;                                           // 0xC4
};
typedef char AsuraGUIMenuWidget_CheckBoxSize[sizeof(Asura_GUIMenu_Widget_CheckBox) == 200 ? 1 : -1];

#endif
