// GUI menu page: one full menu screen. Owns the elements and widgets on it and keeps the active widget (input focus).
// Fades in / out as it opens and closes, runs its init and de-init console commands, and does the back action (a back
// button, or the page it was opened from).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_GUIMenu_Widget_Base.h"
#include "Asura_GUIMenu_Widget_Button.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_GUIMenu_Audio.h"
#include "Asura_GUIMenu_Input.h"
#include "Asura_Bounding_Rectangle.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Viewport.h"
#include "Asura_Render.h"
#include "Asura_Hash.h"
#include "Asura_Maths.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The page states.
enum {
    MENU_PAGE_STATE_FADING_IN = 0x800,
    MENU_PAGE_STATE_FADING_OUT = 0x1000,
    MENU_PAGE_STATE_ACTIVE = 0x2000
};

Asura_GUIMenu_Menu_Page::Asura_GUIMenu_Menu_Page()
    : m_pxActiveWidget(0), m_uHashStartupWidget(0), m_uStartupWidgetOverride(0), m_pxBackButton(0),
      m_uHashBackMenuID(0), m_uMenuPageFlags(7), m_uState(0), m_fStateTimer(0.0f), m_uRefCount(0)
{
    m_uType = ASURA_GUIMENU_TYPEID_MENUPAGE;
    m_xDims.width = m_xDims.height = 0.0f;
    SetupDefaultElements();
}

Asura_GUIMenu_Menu_Page::~Asura_GUIMenu_Menu_Page()
{
}

void Asura_GUIMenu_Menu_Page::Update(float fElapsedTime)
{
    if (Asura_GUIMenu_System::GetFocusedMenuByID() == GetID()) {
        Asura_GUIMenu_System::s_iConsoleVar_ActiveWidget = m_uHashActiveWidget;
    }
    if (m_uState != MENU_PAGE_STATE_FADING_OUT) {
        Asura_GUIMenu_Root::Update(fElapsedTime);
    }
    switch (m_uState) {
    case MENU_PAGE_STATE_FADING_IN:
        if (Asura_GUIMenu_System::IsMenuFadingOut()) {
            return;
        }
        m_fStateTimer -= fElapsedTime;
        if (m_fStateTimer <= 0.0f) {
            m_fStateTimer = 0.0f;
            m_uState = MENU_PAGE_STATE_ACTIVE;
        }
        break;
    case MENU_PAGE_STATE_FADING_OUT:
        m_fStateTimer -= fElapsedTime;
        if (m_fStateTimer <= 0.0f) {
            Asura_GUIMenu_System::EndMenuFadingOut(this);
            m_fStateTimer = 0.0f;
            m_uState = 0;
        }
        break;
    case MENU_PAGE_STATE_ACTIVE:
        m_fStateTimer += fElapsedTime;
        break;
    }
    // An active widget that can no longer be selected loses the focus.
    if (m_pxActiveWidget) {
        unsigned int uType = m_pxActiveWidget->GetType();
        if (uType >= ASURA_GUIMENU_TYPEID_WIDGET_BEGIN && uType < ASURA_GUIMENU_TYPEID_WIDGET_BEGIN + 2000) {
            Asura_GUIMenu_Widget_Base *pxWidget = static_cast<Asura_GUIMenu_Widget_Base *>(m_pxActiveWidget);
            if (!pxWidget->IsSelectable()) {
                Asura_GUIMenu_MessagePump::PostMessage(m_uHashActiveWidget, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_ROLL_OUT, 0,
                                                       0);
                m_pxActiveWidget = 0;
                m_uHashActiveWidget = 0;
            }
        } else {
            m_pxActiveWidget = 0;
            m_uHashActiveWidget = 0;
        }
    }
}

// The startup widget is kept only when it is a widget on this page.
inline void Asura_GUIMenu_Menu_Page::SetStartupWidgetID(unsigned int uHashStartupWidgetID)
{
    Asura_GUIMenu_Root *pxWidget = FindContainerItemByID(uHashStartupWidgetID);
    if (pxWidget && pxWidget->IsWidget()) {
        m_uHashStartupWidget = uHashStartupWidgetID;
    }
}

void Asura_GUIMenu_Menu_Page::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Root::Copy(pxSource);
    const Asura_GUIMenu_Menu_Page *pxSourceMenu = static_cast<const Asura_GUIMenu_Menu_Page *>(pxSource);
    SetDims(pxSourceMenu->GetDims());
    SetStartupWidgetID(pxSourceMenu->m_uHashStartupWidget);
    m_xOnInitCommand.Copy(&pxSourceMenu->m_xOnInitCommand);
    m_xOnDeInitCommand.Copy(&pxSourceMenu->m_xOnDeInitCommand);
    m_uMenuPageFlags = pxSourceMenu->m_uMenuPageFlags;
}

// Selectable widget to focus: the startup widget if any, else the button with the most navigation exits (or the first
// selectable widget).
Asura_GUIMenu_Widget_Base *Asura_GUIMenu_Menu_Page::FindBestWidget() const
{
    Asura_GUIMenu_Widget_Base *pxBestWidget = 0;
    for (unsigned int i = 0; i < m_uContainerPartsCount; i++) {
        unsigned int uType = m_ppxContainerParts[i]->GetType();
        if (uType >= ASURA_GUIMENU_TYPEID_WIDGET_BEGIN && uType < ASURA_GUIMENU_TYPEID_WIDGET_BEGIN + 2000) {
            Asura_GUIMenu_Widget_Base *pxWidget = static_cast<Asura_GUIMenu_Widget_Base *>(m_ppxContainerParts[i]);
            if (pxWidget->IsSelectable()) {
                if (pxBestWidget) {
                    if (pxWidget->GetType() == ASURA_GUIMENU_TYPEID_WIDGET_BUTTON) {
                        if (pxBestWidget->GetType() == ASURA_GUIMENU_TYPEID_WIDGET_BUTTON) {
                            unsigned int uNumLinksBestWidget = 0;
                            unsigned int uNumLinksNewWidget = 0;
                            for (unsigned int u = 0; u < ASURA_GUIMENU_UI_NAV_EXIT_MAX; u++) {
                                if (pxBestWidget->GetNavExitID((Asura_GUIMenu_Navigation_Exit)u)) {
                                    uNumLinksBestWidget++;
                                }
                                if (pxWidget->GetNavExitID((Asura_GUIMenu_Navigation_Exit)u)) {
                                    uNumLinksNewWidget++;
                                }
                            }
                            if (uNumLinksNewWidget > uNumLinksBestWidget) {
                                pxBestWidget = pxWidget;
                            }
                        } else {
                            pxBestWidget = pxWidget;
                        }
                    }
                } else {
                    pxBestWidget = pxWidget;
                }
                if (m_uHashStartupWidget == pxBestWidget->m_uHashID ||
                    m_uStartupWidgetOverride == pxBestWidget->m_uHashID) {
                    return pxBestWidget;
                }
            }
        }
    }
    return pxBestWidget;
}

unsigned int Asura_GUIMenu_Menu_Page::ProcessInputActivity(const Asura_GUIMenu_Input &xInput)
{
    unsigned int uButtonPresses = xInput.m_uButtonPresses;
    unsigned int uButtonsTrapped = 0;
    // The cursor selects the widget under it, unless a click is being dragged.
    if (xInput.m_bUseCursor) {
        bool bDragging = (uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK_HELD)) &&
                         !(uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK));
        if (!bDragging) {
            Asura_GUIMenu_Root *pxWidget = FindSelectableWidgetAtPos(xInput.m_xCursorPos);
            if (pxWidget && pxWidget != m_pxActiveWidget) {
                Asura_GUIMenu_MessagePump::PostMessage(pxWidget->m_uHashID, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_ROLL_IN, 0,
                                                       0);
                if (m_pxActiveWidget) {
                    Asura_GUIMenu_MessagePump::PostMessage(m_pxActiveWidget->m_uHashID, m_uHashID,
                                                           ASURA_GUIMENU_UI_MSG_ON_ROLL_OUT, 0, 0);
                }
                Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_CURSOR_NAVIGATE);
                m_pxActiveWidget = pxWidget;
                m_uHashActiveWidget = pxWidget->m_uHashID;
            }
        }
    }
    if (m_pxActiveWidget) {
        if (Asura_GUIMenu_System::Platform_ProcessMenuBackControls(uButtonPresses, 0)) {
            if (m_pxBackButton && m_pxBackButton->IsSelectable() && m_pxBackButton->GetLinkToHash()) {
                // The back button is pressed as if accepted.
                Asura_GUIMenu_Input xBackInput;
                xBackInput.m_xCursorPos.x = 0.0f;
                xBackInput.m_xCursorPos.y = 0.0f;
                xBackInput.m_bUseCursor = false;
                xBackInput.m_uButtonPresses = 1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT;
                m_pxBackButton->ProcessInputActivity(xBackInput);
                uButtonsTrapped |= 1 << ASURA_GUIMENU_ACTION_BITSHIFT_CANCEL;
            } else if (CanBackOutOfThisMenu()) {
                uButtonsTrapped |= 1 << ASURA_GUIMENU_ACTION_BITSHIFT_CANCEL;
                bool bIsCodeUpdate = false;
                Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_CANCEL);
                Asura_GUIMenu_Menu_Page *pxPageToBackInto = Asura_GUIMenu_System::GetMenuPageByID(GetBackMenuHash(false));
                if (pxPageToBackInto && (pxPageToBackInto->m_uMenuPageFlags & 0x10)) {
                    bIsCodeUpdate = true;
                }
                if (bIsCodeUpdate) {
                    Asura_GUIMenu_System::InitMenuPageData(GetBackMenuHash(false), true);
                } else {
                    Asura_GUIMenu_System::OpenMenuPage(GetBackMenuHash(false), true, false);
                }
                ClearBackMenuHash();
                if (ShouldCloseMenuOnBackAction()) {
                    if (m_uMenuPageFlags & 0x10) {
                        Asura_GUIMenu_System::DeInitMenuPageData(m_uHashID);
                    } else {
                        Asura_GUIMenu_System::CloseMenuPage(m_uHashID);
                    }
                }
            }
        } else {
            uButtonsTrapped = m_pxActiveWidget->ProcessInputActivity(xInput);
        }
    } else {
        Asura_GUIMenu_Widget_Base *pxBestWidget = FindBestWidget();
        if (pxBestWidget) {
            m_pxActiveWidget = pxBestWidget;
            m_uHashActiveWidget = pxBestWidget->m_uHashID;
            Asura_GUIMenu_MessagePump::PostMessage(m_uHashActiveWidget, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_ROLL_IN, 0, 0);
        } else {
            m_uHashActiveWidget = 0;
        }
    }
    return uButtonsTrapped;
}

// Widgets render in the page's state; elements in every state, each flushed to the display.
void Asura_GUIMenu_Menu_Page::Render(unsigned int uState)
{
    if (m_uFlags & 0x100) {
        return;
    }
    if (m_uMenuPageFlags & 0x20) {
        Asura_Render::Platform_AllowFullScreenRendering();
    }
    for (unsigned int i = 0; i < m_uContainerPartsCount; i++) {
        if (!(m_ppxContainerParts[i]->m_uFlags & 0x100)) {
            if (m_ppxContainerParts[i]->IsWidget()) {
                m_ppxContainerParts[i]->Render(m_uState);
            } else {
                m_ppxContainerParts[i]->Render(0x443F);
                Asura_Render::Platform_FlushDisplay();
            }
        }
    }
}

bool Asura_GUIMenu_Menu_Page::IsWidgetOnMenu(unsigned int uHashWidgetID)
{
    bool bRet = false;
    Asura_GUIMenu_Widget_Base *pxWidget = 0;
    Asura_GUIMenu_Menu_Widget_Match *pxMatch = Asura_GUIMenu_System::FastSearchForWidget(uHashWidgetID);
    if (pxMatch && pxMatch->pxMenuPage->m_uHashID == m_uHashID && uHashWidgetID == pxMatch->pxWidgetBase->m_uHashID) {
        pxWidget = pxMatch->pxWidgetBase;
    }
    if (!pxWidget && !pxMatch) {
        pxWidget = FindWidget(uHashWidgetID);
    }
    if (pxWidget) {
        bRet = true;
    }
    return bRet;
}

bool Asura_GUIMenu_Menu_Page::HandleMessage(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bRet = false;
    unsigned int uMessageType = pxMessage->uActionType & 0xFFFF;
    if (uMessageType) {
        switch (uMessageType) {
        case ASURA_GUIMENU_UI_MSG_ON_INIT:
            bRet = OnInit(pxMessage);
            break;
        case ASURA_GUIMENU_UI_MSG_ON_DEINIT:
            bRet = OnDeInit(pxMessage);
            break;
        case ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE:
            bRet = OnDataChange(pxMessage);
            break;
        case ASURA_GUIMENU_UI_MSG_ON_DATA_REQUEST:
            bRet = OnDataRequest(pxMessage);
            break;
        case ASURA_GUIMENU_UI_MSG_ON_CLICKED:
            bRet = OnClicked(pxMessage);
            break;
        case ASURA_GUIMENU_UI_MSG_ON_ROLL_IN:
            // A roll-in names the new active widget.
            if (pxMessage->uToID && pxMessage->uToID != m_uHashID) {
                m_uHashActiveWidget = pxMessage->uToID;
                m_pxActiveWidget = FindWidget(pxMessage->uToID);
                if (m_pxActiveWidget && !m_pxActiveWidget->IsWidget()) {
                    m_pxActiveWidget = 0;
                    m_uHashActiveWidget = 0;
                }
            }
            bRet = OnRollIn(pxMessage);
            break;
        case ASURA_GUIMENU_UI_MSG_ON_ROLL_OUT:
            bRet = OnRollOut(pxMessage);
            break;
        case ASURA_GUIMENU_UI_MSG_ENABLE_DISABLE:
            bRet = OnEnable(pxMessage);
            break;
        }
    }
    return bRet;
}

inline bool Asura_GUIMenu_Menu_Page::OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return false;
}

inline bool Asura_GUIMenu_Menu_Page::OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return false;
}

inline bool Asura_GUIMenu_Menu_Page::OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return false;
}

inline bool Asura_GUIMenu_Menu_Page::OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return false;
}

inline bool Asura_GUIMenu_Menu_Page::OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return false;
}

bool Asura_GUIMenu_Menu_Page::AddToThisContainer(Asura_GUIMenu_Root *pxObject)
{
    bool bRet = false;
    CheckAndExpandContainerIfNecessary();
    if (m_uContainerPartsCount < m_uMaxContainerPartsCount) {
        m_ppxContainerParts[m_uContainerPartsCount++] = pxObject;
        pxObject->m_pxParent = this;
        // Re-set the position so the object's world position follows its new parent.
        Asura_Vector_3 xPos = pxObject->GetLocalPos();
        pxObject->SetLocalPos(xPos);
        bRet = true;
    }
    return bRet;
}

// Messages to the page itself or to everything are handled here. One for a widget goes to that widget (page sees it
// first); otherwise each child is whispered until one handles it.
bool Asura_GUIMenu_Menu_Page::Whisper(const Asura_Message_GUIMenu_Notify *pxNotify)
{
    unsigned int i;
    bool bMessageHandled = false;
    Asura_GUIMenu_Widget_Base *pxWidget = 0;
    bool bIsOwnerOfWidgetHash = false;
    if (pxNotify->uToID == m_uHashID || pxNotify->uToID == 0) {
        bMessageHandled = HandleMessage(pxNotify);
    } else {
        Asura_GUIMenu_Menu_Widget_Match *pxMatch = Asura_GUIMenu_System::FastSearchForWidget(pxNotify->uToID);
        if (pxMatch && pxMatch->pxMenuPage->m_uHashID == m_uHashID &&
            pxNotify->uToID == pxMatch->pxWidgetBase->m_uHashID) {
            pxWidget = pxMatch->pxWidgetBase;
            bIsOwnerOfWidgetHash = true;
        }
        if (!pxMatch) {
            bIsOwnerOfWidgetHash = IsWidgetOnMenu(pxNotify->uToID);
        }
    }
    if (!pxWidget) {
        if ((bIsOwnerOfWidgetHash || pxNotify->uToID == 0) && !bMessageHandled) {
            for (i = 0; i < m_uContainerPartsCount; i++) {
                bMessageHandled = m_ppxContainerParts[i]->Whisper(pxNotify);
                if (bMessageHandled == true && pxNotify->uToID) {
                    break;
                }
            }
        }
    } else {
        HandleMessage(pxNotify);
        bMessageHandled = pxWidget->Whisper(pxNotify);
    }
    return bMessageHandled;
}

Asura_GUIMenu_Dims Asura_GUIMenu_Menu_Page::GetDims() const
{
    return m_xDims;
}

void Asura_GUIMenu_Menu_Page::SetDims(float fWidth, float fHeight)
{
    m_xDims.width = fWidth;
    m_xDims.height = fHeight;
}

void Asura_GUIMenu_Menu_Page::SetDims(const Asura_GUIMenu_Dims &xDims)
{
    SetDims(xDims.width, xDims.height);
}

void Asura_GUIMenu_Menu_Page::SetDims(const Asura_GUIMenu_Dims *pxDims)
{
    SetDims(pxDims->width, pxDims->height);
}

Asura_Bounding_Rectangle Asura_GUIMenu_Menu_Page::GetBoundingRectangle() const
{
    Asura_Bounding_Rectangle xRect;
    GetWorldPos(&xRect.MinX, &xRect.MinY, 0);
    Asura_GUIMenu_Dims xDims = GetDims();
    xRect.MaxX = xRect.MinX + xDims.width;
    xRect.MaxY = xRect.MinY + xDims.height;
    return xRect;
}

void Asura_GUIMenu_Menu_Page::SetStartupOverrideWidgetID(unsigned int uHashStartupOverrideWidgetID)
{
    if (FindContainerObject(uHashStartupOverrideWidgetID)) {
        m_uStartupWidgetOverride = uHashStartupOverrideWidgetID;
    }
}

unsigned int Asura_GUIMenu_Menu_Page::GetMenuPageFlags() const
{
    return m_uMenuPageFlags;
}

void Asura_GUIMenu_Menu_Page::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                                  unsigned int uChunkVersion)
{
    unsigned int uStartupWidget;
    float fWidth, fHeight;
    Asura_GUIMenu_Root::ReadFromChunkStream(xStream, pxParent, 0xFFFFFFFF);
    xStream >> fWidth;
    xStream >> fHeight;
    SetDims(fWidth, fHeight);
    ReadAllChildObjects(xStream, this);
    xStream >> uStartupWidget;
    SetStartupWidgetID(uStartupWidget);
    if (uChunkVersion >= 1) {
        xStream.ReadString(0);
    }
    if (uChunkVersion >= 2) {
        int iPlatform;
        xStream >> iPlatform;
    }
    if (uChunkVersion >= 3) {
        m_xOnInitCommand.ReadFromChunkStream(xStream);
        m_xOnDeInitCommand.ReadFromChunkStream(xStream);
    }
    if (uChunkVersion >= 4) {
        xStream >> m_uMenuPageFlags;
    }
    Asura_GUIMenu_System::AddToMenuList(this);
}

// A centred page is placed so its middle is the viewport's centre.
void Asura_GUIMenu_Menu_Page::ApplyFlagSettings()
{
    if (m_uMenuPageFlags & 8) {
        Asura_Vector_3 xNewPos;
        xNewPos.x = Asura_Viewport::CentreX - 0.5f * m_xDims.width;
        xNewPos.y = Asura_Viewport::CentreY - 0.5f * m_xDims.height;
        xNewPos.z = 0.0f;
        SetLocalPos(xNewPos);
    }
}

bool Asura_GUIMenu_Menu_Page::OnInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bHandledMessage = false;
    if (pxMessage->uToID == m_uHashID) {
        if (m_uState == MENU_PAGE_STATE_FADING_OUT) {
            Asura_GUIMenu_System::EndMenuFadingOut(this);
        }
        RecurseRestartAnimators();
        m_fStateTimer = Asura_Maths::Min(1.0f, GetLongestAnimatorDuration(MENU_PAGE_STATE_FADING_IN));
        m_uState = MENU_PAGE_STATE_FADING_IN;
        for (unsigned int u = 0; u < m_uContainerPartsCount; u++) {
            if (m_ppxContainerParts[u]->GetType() >= ASURA_GUIMENU_TYPEID_WIDGET_BEGIN &&
                m_ppxContainerParts[u]->GetType() <= ASURA_GUIMENU_TYPEID_WIDGET_END) {
                Asura_GUIMenu_MessagePump::PostMessage(m_ppxContainerParts[u]->m_uHashID, m_uHashID,
                                                       ASURA_GUIMENU_UI_MSG_ON_INIT, 0, 0);
            }
        }
        m_xOnInitCommand.Execute(0, 0);
        if (m_uStartupWidgetOverride) {
            m_uHashActiveWidget = m_uStartupWidgetOverride;
            m_uStartupWidgetOverride = 0;
        } else {
            m_uHashActiveWidget = m_uHashStartupWidget;
        }
        if (GetActiveWidgetHash()) {
            m_pxActiveWidget = FindWidget(m_uHashActiveWidget);
            if (m_pxActiveWidget && !m_pxActiveWidget->IsWidget()) {
                m_pxActiveWidget = 0;
                m_uHashActiveWidget = 0;
            }
            // A startup widget without navigation exits gives way to the best widget if that one has any.
            Asura_GUIMenu_Widget_Base *pxBestWidget = FindBestWidget();
            if (m_pxActiveWidget) {
                if (m_pxActiveWidget->IsWidget() && pxBestWidget) {
                    Asura_GUIMenu_Widget_Base *pxWidget = static_cast<Asura_GUIMenu_Widget_Base *>(m_pxActiveWidget);
                    unsigned int uNumLinksBestWidget = 0;
                    unsigned int uNumLinksActiveWidget = 0;
                    for (unsigned int u = 0; u < ASURA_GUIMENU_UI_NAV_EXIT_MAX; u++) {
                        if (pxBestWidget->GetNavExitID((Asura_GUIMenu_Navigation_Exit)u)) {
                            uNumLinksBestWidget++;
                        }
                        if (pxWidget->GetNavExitID((Asura_GUIMenu_Navigation_Exit)u)) {
                            uNumLinksActiveWidget++;
                        }
                    }
                    if (uNumLinksActiveWidget == 0 && uNumLinksBestWidget != 0) {
                        m_pxActiveWidget = pxBestWidget;
                        m_uHashActiveWidget = pxBestWidget->m_uHashID;
                    }
                }
            } else if (pxBestWidget) {
                m_pxActiveWidget = pxBestWidget;
                m_uHashActiveWidget = pxBestWidget->m_uHashID;
            }
            if (m_pxActiveWidget) {
                Asura_GUIMenu_MessagePump::PostMessage(m_uHashActiveWidget, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_ROLL_IN, 0,
                                                       0);
            }
        }
        ApplyFlagSettings();
        bHandledMessage = true;
    }
    return bHandledMessage;
}

bool Asura_GUIMenu_Menu_Page::OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bHandledMessage = false;
    if (pxMessage->uToID == m_uHashID) {
        m_fStateTimer = Asura_Maths::Min(1.0f, GetLongestAnimatorDuration(MENU_PAGE_STATE_FADING_OUT));
        m_uState = MENU_PAGE_STATE_FADING_OUT;
        Asura_GUIMenu_System::StartMenuFadingOut(this);
        m_xOnDeInitCommand.Execute(0, 0);
        for (unsigned int u = 0; u < m_uContainerPartsCount; u++) {
            Asura_GUIMenu_MessagePump::PostMessage(m_ppxContainerParts[u]->m_uHashID, m_uHashID,
                                                   ASURA_GUIMENU_UI_MSG_ON_DEINIT, 0, 0);
        }
        bHandledMessage = true;
    }
    return bHandledMessage;
}

bool Asura_GUIMenu_Menu_Page::OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bHandledMessage = false;
    if (pxMessage->uToID == m_uHashID) {
        Asura_GUIMenu_MessagePump::PostMessage(0, pxMessage->uFromID, ASURA_GUIMENU_UI_MSG_ON_DATA_REQUEST, 0, 0);
        bHandledMessage = true;
    }
    return bHandledMessage;
}

float Asura_GUIMenu_Menu_Page::GetLongestAnimatorDuration(unsigned int uStateFlags) const
{
    float fLongestDuration = Asura_GUIMenu_Root::GetLongestAnimatorDuration(uStateFlags);
    for (unsigned int u = 0; u < m_uContainerPartsCount; u++) {
        fLongestDuration =
            Asura_Maths::Max(fLongestDuration, m_ppxContainerParts[u]->GetLongestAnimatorDuration(uStateFlags));
    }
    return fLongestDuration;
}

bool Asura_GUIMenu_Menu_Page::CanBackOutOfThisMenu() const
{
    return (m_uMenuPageFlags & 2) != 0;
}

void Asura_GUIMenu_Menu_Page::SetBackButton(Asura_GUIMenu_Widget_Button *pxButton)
{
    m_pxBackButton = pxButton;
}

void Asura_GUIMenu_Menu_Page::ClearBackButton(Asura_GUIMenu_Widget_Button *pxButton)
{
    m_pxBackButton = 0;
}

// Page to back into: the back menu, or, when that page can't be backed into, the page it would back into; clears the
// back links passed on the way.
unsigned int Asura_GUIMenu_Menu_Page::GetBackMenuHash(bool bGetLocalOnly)
{
    unsigned int uHashBackID = m_uHashBackMenuID;
    if (!bGetLocalOnly) {
        Asura_GUIMenu_Menu_Page *pxMenuPage = Asura_GUIMenu_System::FindMenuPageByID(uHashBackID);
        while (pxMenuPage) {
            if (pxMenuPage->m_uMenuPageFlags & 1) {
                uHashBackID = pxMenuPage->m_uHashID;
                break;
            }
            uHashBackID = pxMenuPage->GetBackMenuHash(false);
            pxMenuPage->m_uHashBackMenuID = 0;
            pxMenuPage = Asura_GUIMenu_System::FindMenuPageByID(uHashBackID);
        }
    }
    return uHashBackID;
}

void Asura_GUIMenu_Menu_Page::SetBackMenuHash(unsigned int uHashBackMenuID)
{
    m_uHashBackMenuID = uHashBackMenuID;
}

void Asura_GUIMenu_Menu_Page::SetupDefaultElements()
{
}

void Asura_GUIMenu_Menu_Page::ForceGenerateAllSubIDs()
{
    GenerateHashID();
    for (unsigned int i = 0; i < m_uContainerPartsCount; i++) {
        m_ppxContainerParts[i]->ForceGenerateAllSubIDs();
    }
}

// Full page name = its parents' names and its own, joined by '/'.
void Asura_GUIMenu_Menu_Page::OutputGUIMenuIDInfo(const Asura_String &xOutputFileName)
{
    unsigned int i;
    Asura_GUIMenu_Root *pxParent = m_pxParent;
    Asura_String xActual("");
    Asura_String xTemp;
    unsigned int uHashID;
    while (pxParent) {
        xTemp = xActual;
        xActual = pxParent->m_xName;
        xActual += "/";
        xActual += xTemp;
        pxParent = pxParent->m_pxParent;
    }
    xActual += m_xName.GetString();
    uHashID = Asura_GetHashID(xActual.GetString());
    for (i = 0; i < m_uContainerPartsCount; i++) {
        m_ppxContainerParts[i]->OutputGUIMenuIDInfo(xOutputFileName);
    }
}

Asura_GUIMenu_Widget_Base *Asura_GUIMenu_Menu_Page::FindWidget(const unsigned int uHashWidgetID) const
{
    unsigned int i;
    Asura_GUIMenu_Widget_Base *pxFoundWidget = 0;
    Asura_GUIMenu_Menu_Widget_Match *pxMatch = Asura_GUIMenu_System::FastSearchForWidget(uHashWidgetID);
    if (pxMatch && pxMatch->pxMenuPage->m_uHashID == m_uHashID && uHashWidgetID == pxMatch->pxWidgetBase->m_uHashID) {
        pxFoundWidget = pxMatch->pxWidgetBase;
    }
    if (!pxFoundWidget) {
        for (i = 0; i < m_uContainerPartsCount; i++) {
            if (uHashWidgetID == m_ppxContainerParts[i]->m_uHashID) {
                pxFoundWidget = static_cast<Asura_GUIMenu_Widget_Base *>(m_ppxContainerParts[i]);
                Asura_GUIMenu_System::AddWidgetToSearchCache(pxFoundWidget, this);
                break;
            }
            Asura_GUIMenu_Root *pxFoundRoot = m_ppxContainerParts[i]->FindContainerItemByID(uHashWidgetID);
            if (pxFoundRoot && pxFoundRoot->GetType() >= ASURA_GUIMENU_TYPEID_WIDGET_BEGIN &&
                pxFoundRoot->GetType() <= ASURA_GUIMENU_TYPEID_WIDGET_END) {
                pxFoundWidget = static_cast<Asura_GUIMenu_Widget_Base *>(pxFoundRoot);
                Asura_GUIMenu_System::AddWidgetToSearchCache(pxFoundWidget, this);
                break;
            }
            if (pxFoundWidget) {
                break;
            }
        }
    }
    return pxFoundWidget;
}

float Asura_GUIMenu_Menu_Page::GetTimeActive() const
{
    if (m_uState == MENU_PAGE_STATE_ACTIVE) {
        return m_fStateTimer;
    }
    return 0.0f;
}

// On the page when inside the page's rect (edges included).
inline bool Asura_GUIMenu_Menu_Page::ContainsPos(const Asura_Vector_2 &xPos) const
{
    Asura_Bounding_Rectangle xRect = GetBoundingRectangle();
    if (xPos.x >= xRect.MinX && xPos.x <= xRect.MaxX && xPos.y >= xRect.MinY && xPos.y <= xRect.MaxY) {
        return true;
    }
    return false;
}
