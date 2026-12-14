// Base of every selectable menu widget. Routes notification messages to its hooks, moves the selection along its four
// navigation exits (skipping unselectable ones), and reports accept buttons and pointer clicks.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Widget_Base.h"
#include "Asura_GUIMenu_Input.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_GUIMenu_Audio.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Render.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_Widget_Base::Asura_GUIMenu_Widget_Base()
    : m_bSelectable(true), m_bCanBeSelectable(true), m_bCursorOver(false),
      m_uCurrentState(ASURA_GUIMENU_WIDGET_STATE_DEFAULT)
{
    for (unsigned int u = 0; u < ASURA_GUIMENU_UI_NAV_EXIT_MAX; u++)
    {
        m_auHashNavID[u] = 0;
    }
}

Asura_GUIMenu_Widget_Base::~Asura_GUIMenu_Widget_Base()
{
}

void Asura_GUIMenu_Widget_Base::Update(float fDelta)
{
    Asura_GUIMenu_Root::Update(fDelta);

    switch (m_uCurrentState)
    {
    case ASURA_GUIMENU_WIDGET_STATE_ROLL_ON:
        m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_HILIGHTED;
        break;
    case ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF:
        m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_DEFAULT;
        break;
    }
}

void Asura_GUIMenu_Widget_Base::Render(unsigned int uState)
{
    if (m_uFlags & 0x100)
        return;

    for (unsigned int u = 0; u < m_uContainerPartsCount; u++)
    {
        if (m_ppxContainerParts[u]->IsActionEnabled(m_uCurrentState))
        {
            m_ppxContainerParts[u]->Render(uState | m_uCurrentState);
            Asura_Render::Platform_FlushDisplay();
        }
    }
}

void Asura_GUIMenu_Widget_Base::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Root::Copy(pxSource);
    m_bCanBeSelectable = static_cast<const Asura_GUIMenu_Widget_Base *>(pxSource)->m_bCanBeSelectable;
}

unsigned int Asura_GUIMenu_Widget_Base::ProcessNavigationInput(unsigned int uButtonPresses)
{
    unsigned int uButtonsTrapped = 0;
    bool bNavigateChange = false;
    unsigned int uHashExitID = 0;

    if (uButtonPresses & 1)
    {
        uHashExitID = GetNavExitID(ASURA_GUIMENU_UI_NAV_EXIT_UP);
        if (uHashExitID)
        {
            uButtonsTrapped |= 1;
        }
        bNavigateChange = true;
    }
    else if (uButtonPresses & 2)
    {
        uHashExitID = GetNavExitID(ASURA_GUIMENU_UI_NAV_EXIT_DOWN);
        if (uHashExitID)
        {
            uButtonsTrapped |= 2;
        }
        bNavigateChange = true;
    }
    else if (uButtonPresses & 4)
    {
        uHashExitID = GetNavExitID(ASURA_GUIMENU_UI_NAV_EXIT_LEFT);
        if (uHashExitID)
        {
            uButtonsTrapped |= 4;
        }
        bNavigateChange = true;
    }
    else if (uButtonPresses & 8)
    {
        uHashExitID = GetNavExitID(ASURA_GUIMENU_UI_NAV_EXIT_RIGHT);
        if (uHashExitID)
        {
            uButtonsTrapped |= 8;
        }
        bNavigateChange = true;
    }

    if (uHashExitID)
    {
        Asura_GUIMenu_MessagePump::PostMessage(uHashExitID, m_uHashID, 4, 0, 0);
        Asura_GUIMenu_MessagePump::PostMessage(m_uHashID, m_uHashID, 5, 0, 0);
    }

    if (bNavigateChange)
    {
        if (uHashExitID)
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_NAVIGATE);
        else
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
    }

    return uButtonsTrapped;
}

unsigned int Asura_GUIMenu_Widget_Base::ProcessInputActivity(const Asura_GUIMenu_Input &xInput)
{
    unsigned int u, uAcceptType = 0xffffffff;
    unsigned int uButtonsTrapped;
    unsigned int uButtonPresses = xInput.m_uButtonPresses;
    uButtonsTrapped = ProcessNavigationInput(uButtonPresses);

    if (!uButtonsTrapped)
    {
        for (u = 4; u < 14; u++)
        {
            if (uButtonPresses & (1 << u))
            {
                uAcceptType = 1 << u;
                uButtonsTrapped |= 1 << u;
            }
        }
    }

    if (xInput.m_bUseCursor && ContainsPos(xInput.m_xCursorPos) && (uButtonPresses & 0x40000000))
    {
        uAcceptType = 0x40000000;
        uButtonsTrapped |= 0x40000000;
    }

    if ((int)uAcceptType != -1)
    {
        Asura_GUIMenu_MessagePump::PostMessage(m_uHashID, m_uHashID, 3, GetType(), uButtonsTrapped);
    }

    return uButtonsTrapped;
}

void Asura_GUIMenu_Widget_Base::SetHiddenByConditionVar(bool bTF)
{
    Asura_GUIMenu_Root::SetHiddenByConditionVar(bTF);
    m_bSelectable = !bTF;
}

bool Asura_GUIMenu_Widget_Base::HandleMessage(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bRet = false;
    Asura_GUIMenu_Widget_State eCurrentState = m_uCurrentState;

    switch (pxMessage->uActionType & 0xffff)
    {
    case 7:
        bRet = OnInit(pxMessage);
        break;
    case 8:
        bRet = OnDeInit(pxMessage);
        break;
    case 1:
        bRet = OnDataChange(pxMessage);
        break;
    case 2:
        bRet = OnDataRequest(pxMessage);
        break;
    case 3:
        if (eCurrentState != ASURA_GUIMENU_WIDGET_STATE_DISABLED)
            bRet = OnClicked(pxMessage);
        break;
    case 4:
        m_bCursorOver = true;
        if (eCurrentState != ASURA_GUIMENU_WIDGET_STATE_DISABLED)
            bRet = OnRollIn(pxMessage);
        break;
    case 5:
        m_bCursorOver = false;
        if (eCurrentState != ASURA_GUIMENU_WIDGET_STATE_DISABLED)
            bRet = OnRollOut(pxMessage);
        break;
    case 6:
        bRet = OnEnable(pxMessage);
        break;
    }

    return bRet;
}

unsigned int Asura_GUIMenu_Widget_Base::GetNavExitID(Asura_GUIMenu_Navigation_Exit eExit) const
{
    unsigned int auHashIDs[64];
    return GetNavExitID_Internal(eExit, auHashIDs, 0);
}

#pragma auto_inline off
unsigned int Asura_GUIMenu_Widget_Base::GetNavExitID_Internal(Asura_GUIMenu_Navigation_Exit uExit,
                                                               unsigned int *puHashIds, unsigned int uCount) const
{
    unsigned int uHashExitID = m_auHashNavID[uExit];

    if (uHashExitID)
    {
        for (unsigned int u = 0; u < uCount; u++)
        {
            if (puHashIds[u] == uHashExitID)
            {
                return 0;
            }
        }

        Asura_GUIMenu_Widget_Base *pxWidgetBase = Asura_GUIMenu_System::FindWidgetObjectByID(uHashExitID);
        if (pxWidgetBase && !pxWidgetBase->IsSelectable() && uCount < 64)
        {
            puHashIds[uCount] = uHashExitID;
            return pxWidgetBase->GetNavExitID_Internal(uExit, puHashIds, uCount + 1);
        }
    }

    return uHashExitID;
}

#pragma auto_inline reset

Asura_GUIMenu_Root *Asura_GUIMenu_Widget_Base::FindSelectableWidgetAtPos(const Asura_Vector_2 &xPos)
{
    if (IsSelectable() && ContainsPos(xPos))
    {
        return this;
    }
    return Asura_GUIMenu_Root::FindSelectableWidgetAtPos(xPos);
}

bool Asura_GUIMenu_Widget_Base::Whisper(const Asura_Message_GUIMenu_Notify *pxNotify)
{
    unsigned int u;
    bool bMessageHandled = false;

    if (pxNotify->uToID == m_uHashID || pxNotify->uToID == 0)
    {
        bMessageHandled = HandleMessage(pxNotify);
    }

    if (!bMessageHandled || pxNotify->uToID == 0)
    {
        for (u = 0; u < m_uContainerPartsCount; u++)
        {
            bMessageHandled = m_ppxContainerParts[u]->Whisper(pxNotify);
            if (bMessageHandled == true && pxNotify->uToID != 0)
            {
                break;
            }
        }
    }

    return bMessageHandled;
}

bool Asura_GUIMenu_Widget_Base::OnInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    for (unsigned int u = 0; u < m_uContainerPartsCount; u++)
    {
        if (m_ppxContainerParts[u]->GetType() >= 2000 && m_ppxContainerParts[u]->GetType() <= 2999)
        {
            Asura_GUIMenu_MessagePump::PostMessage(m_ppxContainerParts[u]->m_uHashID, m_uHashID, 7, 0, 0);
        }
    }
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_DEFAULT;
    return false;
}

void Asura_GUIMenu_Widget_Base::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                                    unsigned int uChunkVersion)
{
    Asura_GUIMenu_Root::ReadFromChunkStream(xStream, pxParent, 0xffffffff);

    unsigned int uLocalChunkVersion = ReadVersionNumber(xStream);
    if (CheckVersionNumber(uLocalChunkVersion, ASURA_GUIMENU_CHUNK_TYPE_WIDGET_BASE) == true)
    {
        for (unsigned int u = 0; u < ASURA_GUIMENU_UI_NAV_EXIT_MAX; u++)
        {
            xStream >> m_auHashNavID[u];
        }
        if (uLocalChunkVersion >= 1)
        {
            xStream >> m_bCanBeSelectable;
        }
    }
}
