// GUI button widget. Clicks on its accept buttons (or after its auto-click time), follows its hot link (a widget on its
// own menu gets the focus, another menu page opens) and runs its commands. Back buttons register with their menu page.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Widget_Button.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_GUIMenu_Audio.h"
#include "Asura_Chunk_Stream.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_Widget_Button::Asura_GUIMenu_Widget_Button()
    : m_uButtonFlags(ASURA_GUIMENU_BUTTON_FLAG_CLOSE_AFTER_HOT_LINK), m_uHashLinkToObject(0), m_fMinTimeBeforeActive(0.0f), m_fTimeBeforeAutoclick(0.0f)
{
    m_uType = ASURA_GUIMENU_TYPEID_WIDGET_BUTTON;
}

Asura_GUIMenu_Widget_Button::~Asura_GUIMenu_Widget_Button()
{
}

void Asura_GUIMenu_Widget_Button::Update(float fElapsedTime)
{
    Asura_GUIMenu_Menu_Page *pxMenuPage = FindOwnerMenu();
    if (!pxMenuPage)
        return;

    float fMenuActiveTime = pxMenuPage->GetTimeActive();
    bool bHiddenByTimer = fMenuActiveTime < m_fMinTimeBeforeActive;
    m_xDisplayConditions.SetForceHidden(bHiddenByTimer);
    Asura_GUIMenu_Root::Update(fElapsedTime);

    if (IsSelectable() && (m_uButtonFlags & ASURA_GUIMENU_BUTTON_FLAG_AUTO_CLICK) && fMenuActiveTime >= m_fTimeBeforeAutoclick &&
        Asura_GUIMenu_System::GetFocusedMenuByID() == pxMenuPage->GetID()) {
        if (m_uCurrentState != ASURA_GUIMENU_WIDGET_STATE_CLICKED)
            DoClickActions(1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT);
        return;
    }

    if (IsSelectable() && (m_uButtonFlags & ASURA_GUIMENU_BUTTON_FLAG_ACCEPT_ON_ACTIONS) &&
        Asura_GUIMenu_System::GetFocusedMenuByID() == pxMenuPage->GetID() &&
        FindOwnerMenu()->GetActiveWidgetHash() != GetID()) {
        unsigned int uButtonInput = Asura_GUIMenu_System::s_uButtonInput;
        unsigned int uButtons = 0;
        for (unsigned int u = ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT; u < ASURA_GUIMENU_ACTION_BITSHIFT_ALT_ACCEPT9 + 1; u++) {
            if (uButtonInput & (1 << u))
                uButtons |= 1 << u;
        }
        if (uButtons) {
            DoClickActions(uButtons);
            return;
        }
    }

    switch (m_uCurrentState) {
    case ASURA_GUIMENU_WIDGET_STATE_ROLL_ON:
        m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_HILIGHTED;
        break;
    case ASURA_GUIMENU_WIDGET_STATE_HILIGHTED:
        if (!IsSelectable()) {
            for (unsigned int u = 0; u < ASURA_GUIMENU_UI_NAV_EXIT_MAX; u++) {
                unsigned int uExitHash = GetNavExitID((Asura_GUIMenu_Navigation_Exit)u);
                if (uExitHash) {
                    Asura_GUIMenu_MessagePump::PostMessage(uExitHash, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_ROLL_IN, 0, 0);
                    Asura_GUIMenu_MessagePump::PostMessage(m_uHashID, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_ROLL_OUT, 0, 0);
                    break;
                }
            }
        }
        break;
    case ASURA_GUIMENU_WIDGET_STATE_CLICKED:
        m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_HILIGHTED;
        break;
    case ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF:
        m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_DEFAULT;
        break;
    }
}

void Asura_GUIMenu_Widget_Button::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Widget_Base::Copy(pxSource);
    const Asura_GUIMenu_Widget_Button *pxSourceButton = (const Asura_GUIMenu_Widget_Button *)pxSource;
    m_uButtonFlags = pxSourceButton->m_uButtonFlags;
    m_uHashLinkToObject = pxSourceButton->m_uHashLinkToObject;
    m_xCommandManager.Copy(&pxSourceButton->m_xCommandManager);
    m_fMinTimeBeforeActive = pxSourceButton->m_fMinTimeBeforeActive;
    m_fTimeBeforeAutoclick = pxSourceButton->m_fTimeBeforeAutoclick;
}

bool Asura_GUIMenu_Widget_Button::OnInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    Asura_GUIMenu_Widget_Base::OnInit(pxMessage);
    if (m_uButtonFlags & ASURA_GUIMENU_BUTTON_FLAG_BACK_BUTTON) {
        Asura_GUIMenu_Menu_Page *pxMenuPage = FindOwnerMenu();
        if (pxMenuPage)
            pxMenuPage->SetBackButton(this);
    }
    m_xDisplayConditions.SetForceHidden(false);
    return true;
}

bool Asura_GUIMenu_Widget_Button::OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (m_uButtonFlags & ASURA_GUIMENU_BUTTON_FLAG_BACK_BUTTON) {
        Asura_GUIMenu_Menu_Page *pxMenuPage = FindOwnerMenu();
        if (pxMenuPage)
            pxMenuPage->ClearBackButton(this);
    }
    m_xDisplayConditions.SetForceHidden(false);
    return true;
}

bool Asura_GUIMenu_Widget_Button::OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

bool Asura_GUIMenu_Widget_Button::OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

bool Asura_GUIMenu_Widget_Button::OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (!IsSelectable())
        return false;
    DoClickActions(pxMessage->uData);
    return true;
}

void Asura_GUIMenu_Widget_Button::DoClickActions(unsigned int uButton)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_CLICKED;
    if (uButton == (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK))
        uButton = (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT);

    bool bHotLinkUsed = false;
    bool bPlaySoundEffect = true;
    if (uButton & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT)) {
        bool bIsSoundEffectPlayed = false;
        bHotLinkUsed = UseHotLink(bIsSoundEffectPlayed);
        bPlaySoundEffect = !bIsSoundEffectPlayed;
    }

    if (GetFlag(0x80) == true && (uButton & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT)))
        Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_CLICKED,
                                               ASURA_GUIMENU_TYPEID_WIDGET_BUTTON, 0);

    m_xCommandManager.Execute(uButton, bPlaySoundEffect);

    if (bHotLinkUsed) {
        Asura_GUIMenu_Root *pxMenuPage = Asura_GUIMenu_System::FindParentMenuOfObjectID(m_uHashID);
        if (pxMenuPage)
            Asura_GUIMenu_System::CloseMenuPage(pxMenuPage->m_uHashID);
    }
}

bool Asura_GUIMenu_Widget_Button::OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_ON;
    return true;
}

bool Asura_GUIMenu_Widget_Button::OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF;
    return true;
}

bool Asura_GUIMenu_Widget_Button::OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    Asura_GUIMenu_Widget_State eNewState;
    if (pxMessage->uData) {
        if (m_bCursorOver)
            eNewState = ASURA_GUIMENU_WIDGET_STATE_HILIGHTED;
        else
            eNewState = ASURA_GUIMENU_WIDGET_STATE_DEFAULT;
    } else {
        eNewState = ASURA_GUIMENU_WIDGET_STATE_DISABLED;
    }
    m_uCurrentState = eNewState;
    return true;
}

inline void Asura_GUIMenu_Widget_Button::PlayHotLinkSoundEffect()
{
    if (!(m_uButtonFlags & ASURA_GUIMENU_BUTTON_FLAG_AUTO_CLICK)) {
        if (m_uButtonFlags & ASURA_GUIMENU_BUTTON_FLAG_BACK_BUTTON)
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_CANCEL);
        else
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_ACCEPT);
    }
}

bool Asura_GUIMenu_Widget_Button::UseHotLink(bool &bIsSoundEffectPlayed)
{
    Asura_GUIMenu_Root *pxHotLinkObject;
    Asura_GUIMenu_Root *pxOwnerMenuOfThis;
    Asura_GUIMenu_Root *pxOwnerMenuOfHotLink;
    unsigned int uWidgetHash = m_uHashLinkToObject;
    bIsSoundEffectPlayed = false;
    if (uWidgetHash) {
        pxHotLinkObject = Asura_GUIMenu_System::FindRootObjectByID(uWidgetHash);
        if (pxHotLinkObject) {
            pxOwnerMenuOfThis = Asura_GUIMenu_System::FindParentMenuOfObjectID(m_uHashID);
            pxOwnerMenuOfHotLink =
                Asura_GUIMenu_System::FindParentMenuOfObjectID(uWidgetHash);
            if (pxHotLinkObject->GetType() != ASURA_GUIMENU_TYPEID_MENUPAGE) {
                if (pxOwnerMenuOfThis == pxOwnerMenuOfHotLink) {
                    Asura_GUIMenu_MessagePump::PostMessage(uWidgetHash, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_ROLL_IN, 0, 0);
                    Asura_GUIMenu_MessagePump::PostMessage(m_uHashID, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_ROLL_OUT, 0, 0);
                } else {
                    PlayHotLinkSoundEffect();
                    bIsSoundEffectPlayed = true;
                    Asura_GUIMenu_System::OpenMenuPageOnWidget(pxOwnerMenuOfHotLink->m_uHashID, uWidgetHash,
                                                               true, !(m_uButtonFlags & ASURA_GUIMENU_BUTTON_FLAG_NO_BACK_LINK));
                    if (m_uButtonFlags & ASURA_GUIMENU_BUTTON_FLAG_CLOSE_AFTER_HOT_LINK)
                        return pxOwnerMenuOfThis != 0;
                }
            } else if (pxOwnerMenuOfThis != pxHotLinkObject) {
                PlayHotLinkSoundEffect();
                bIsSoundEffectPlayed = true;
                Asura_GUIMenu_System::OpenMenuPage(uWidgetHash, true, !(m_uButtonFlags & ASURA_GUIMENU_BUTTON_FLAG_NO_BACK_LINK));
                if (m_uButtonFlags & ASURA_GUIMENU_BUTTON_FLAG_CLOSE_AFTER_HOT_LINK)
                    return pxOwnerMenuOfThis != 0;
            }
        }
    } else if (m_uButtonFlags & ASURA_GUIMENU_BUTTON_FLAG_CLOSE_AFTER_HOT_LINK) {
        if (Asura_GUIMenu_System::FindParentMenuOfObjectID(m_uHashID)) {
            PlayHotLinkSoundEffect();
            bIsSoundEffectPlayed = true;
            return true;
        }
    }
    return false;
}

unsigned int Asura_GUIMenu_Widget_Button::GetLinkToHash() const
{
    return m_uHashLinkToObject;
}

void Asura_GUIMenu_Widget_Button::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject,
                                                      unsigned int uChunkVersion)
{
    Asura_GUIMenu_Widget_Base::ReadFromChunkStream(xStream, pxParentObject, 0xffffffff);
    ReadAllChildObjects(xStream, this);
    xStream >> m_uHashLinkToObject;
    xStream >> m_uButtonFlags;
    if (uChunkVersion == 1) {
        m_xCommandManager.SetActionButtonCount(1);
        Asura_GUIMenu_ActionButtonCommand *pxAction = m_xCommandManager.GetActionButtonCommandData(0);
        if (pxAction)
            pxAction->m_xCommand.ReadFromChunkStream(xStream);
    }
    if (uChunkVersion >= 2)
        m_xCommandManager.ReadFromChunkStream(xStream);
    if (uChunkVersion >= 3) {
        xStream >> m_fMinTimeBeforeActive;
        xStream >> m_fTimeBeforeAutoclick;
    }
}

void Asura_GUIMenu_Widget_Button::SetupDefaultElements()
{
}
