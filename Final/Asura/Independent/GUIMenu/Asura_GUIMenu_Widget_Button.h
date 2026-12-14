#ifndef ASURA_GUIMENU_WIDGET_BUTTON_H
#define ASURA_GUIMENU_WIDGET_BUTTON_H

#include "Asura_GUIMenu_Widget_Base.h"
#include "Asura_GUIMenu_CommandManager.h"

// Menu button. A click runs its commands and can follow a hot link to another menu page or widget. Can also click
// itself after a set time.
class Asura_GUIMenu_Widget_Button : public Asura_GUIMenu_Widget_Base {
public:
    // Button flags.
    enum {
        ASURA_GUIMENU_BUTTON_FLAG_CLOSE_AFTER_HOT_LINK = 0x01,
        ASURA_GUIMENU_BUTTON_FLAG_AUTO_CLICK = 0x02,
        ASURA_GUIMENU_BUTTON_FLAG_NO_BACK_LINK = 0x04,
        ASURA_GUIMENU_BUTTON_FLAG_BACK_BUTTON = 0x08,
        ASURA_GUIMENU_BUTTON_FLAG_ACCEPT_ON_ACTIONS = 0x10
    };
    Asura_GUIMenu_Widget_Button();
    virtual ~Asura_GUIMenu_Widget_Button();
    virtual void Update(float fElapsedTime);
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
    virtual bool OnInit(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage);
    virtual bool OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage);
    unsigned int GetLinkToHash() const;
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject,
                                     unsigned int uChunkVersion);
protected:
    virtual void SetupDefaultElements();
    bool UseHotLink(bool &bIsSoundEffectPlayed);
    void DoClickActions(unsigned int uButton);
    void PlayHotLinkSoundEffect();

    // Button flags: 0x01 close the owning menu after a hot link, 0x02 auto-click, 0x04 no back link,
    // 0x08 back button (alternative sound), 0x10 accept on its action buttons.
    unsigned int m_uButtonFlags;                                             // 0xB0
    unsigned int m_uHashLinkToObject;                                        // 0xB4 hot link target
    Asura_GUIMenu_CommandManager m_xCommandManager;                          // 0xB8 commands run on a click
    float m_fMinTimeBeforeActive;                                            // 0xC0
    float m_fTimeBeforeAutoclick;                                            // 0xC4
};
typedef char AsuraGUIMenuWidget_ButtonSize[sizeof(Asura_GUIMenu_Widget_Button) == 200 ? 1 : -1];

#endif
