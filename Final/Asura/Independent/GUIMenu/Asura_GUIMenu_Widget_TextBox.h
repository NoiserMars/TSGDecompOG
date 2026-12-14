#ifndef ASURA_GUIMENU_WIDGET_TEXTBOX_H
#define ASURA_GUIMENU_WIDGET_TEXTBOX_H

#include "Asura_GUIMenu_Widget_Base.h"
#include "Asura_GUIMenu_ConsoleVar.h"

class Asura_GUIMenu_Element_Text;

// Menu text box. Editable entry shown through one of its text elements, typed with the platform's text input.
// Optional password field, optional console-variable tie.
class Asura_GUIMenu_Widget_TextBox : public Asura_GUIMenu_Widget_Base {
public:
    Asura_GUIMenu_Widget_TextBox();
    virtual ~Asura_GUIMenu_Widget_TextBox();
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
public:
    virtual void TextInputEnded();
    bool SetActiveText(unsigned int uHashTextElement);
protected:
    void BuildDisplayParams();
public:
    // Allocates the entry string for the given number of characters.
    void SetTextEntryMaxChars(unsigned int uMaxChars);
    wchar_t *GetTextEntryString() const { return m_wszTextEntryString; }

private:
    float m_fOffsetYLimit;                                                   // 0xB0
    Asura_GUIMenu_Element_Text *m_pxActiveTextElement;                       // 0xB4 the text element showing the entry
    unsigned int m_uActiveTextFlagBackup;                                    // 0xB8
    wchar_t *m_wszTextEntryString;                                           // 0xBC
    unsigned int m_uTextEntryMaxChars;                                       // 0xC0
    bool m_bIsPasswordField;                                                 // 0xC4
    bool m_bAllowBlankString;                                                // 0xC5
    Asura_GUIMenu_ConsoleVar m_xConsoleVar;                                  // 0xC8
};
typedef char AsuraGUIMenuWidget_TextBoxSize[sizeof(Asura_GUIMenu_Widget_TextBox) == 216 ? 1 : -1];

#endif
