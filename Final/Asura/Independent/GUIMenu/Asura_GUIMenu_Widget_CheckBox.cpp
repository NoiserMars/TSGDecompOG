// GUI check box widget. Toggles on its activate buttons or a pointer click; broadcasts its state (message 1, widget
// type 2002) and mirrors it into its console variable. Flag bit 0 = trap navigation input itself.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Widget_CheckBox.h"
#include "Asura_GUIMenu_Input.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_GUIMenu_Audio.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Render.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_Widget_CheckBox::Asura_GUIMenu_Widget_CheckBox() : m_bIsOn(false), m_uCheckboxFlags(0)
{
    m_uType = ASURA_GUIMENU_TYPEID_WIDGET_CHECKBOX;
}

Asura_GUIMenu_Widget_CheckBox::~Asura_GUIMenu_Widget_CheckBox()
{
}

void Asura_GUIMenu_Widget_CheckBox::Render(unsigned int uState)
{
    if (m_uFlags & 0x100)
        return;

    for (unsigned int u = 0; u < m_uContainerPartsCount; u++) {
        if (m_ppxContainerParts[u]->IsActionEnabled(m_uCurrentState) == true &&
            m_ppxContainerParts[u]->IsDisplayConditionMet(m_bIsOn) == true) {
            m_ppxContainerParts[u]->Render(uState | m_uCurrentState);
            Asura_Render::Platform_FlushDisplay();
        }
    }
}

void Asura_GUIMenu_Widget_CheckBox::Update(float fElapsedTime)
{
    Asura_GUIMenu_Root::Update(fElapsedTime);

    switch (m_uCurrentState) {
    case ASURA_GUIMENU_WIDGET_STATE_ROLL_ON:
        m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_HILIGHTED;
        break;
    case ASURA_GUIMENU_WIDGET_STATE_CLICKED:
        m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_HILIGHTED;
        break;
    case ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF:
        m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_DEFAULT;
        break;
    }
}

void Asura_GUIMenu_Widget_CheckBox::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Widget_Base::Copy(pxSource);
    const Asura_GUIMenu_Widget_CheckBox *pxSourceCheckbox = (const Asura_GUIMenu_Widget_CheckBox *)pxSource;
    m_xConsoleVar.Copy(&pxSourceCheckbox->m_xConsoleVar);
    m_uCheckboxFlags = pxSourceCheckbox->m_uCheckboxFlags;
}

unsigned int Asura_GUIMenu_Widget_CheckBox::ProcessInputActivity(const Asura_GUIMenu_Input &xInput)
{
    unsigned int uButtonsTrapped = 0;
    unsigned int uButtons = xInput.m_uButtonPresses;

    if (m_uCheckboxFlags & 1) {
        bool bNavigated = false;
        bool bToggled = false;
        unsigned int uExitID = 0;

        if (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_UP)) {
            uExitID = GetNavExitID(ASURA_GUIMENU_UI_NAV_EXIT_UP);
            uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_UP);
            bNavigated = true;
        } else if (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_DOWN)) {
            uExitID = GetNavExitID(ASURA_GUIMENU_UI_NAV_EXIT_DOWN);
            uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_DOWN);
            bNavigated = true;
        } else if (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_LEFT)) {
            uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_LEFT);
            bToggled = true;
        } else if (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_RIGHT)) {
            uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_RIGHT);
            bToggled = true;
        }

        if (xInput.m_bUseCursor && ContainsPos(xInput.m_xCursorPos) && (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK))) {
            uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK);
            bToggled = true;
        }

        if (uExitID) {
            Asura_GUIMenu_MessagePump::PostMessage(uExitID, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_ROLL_IN, 0, 0);
            Asura_GUIMenu_MessagePump::PostMessage(m_uHashID, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_ROLL_OUT, 0, 0);
        }

        if (bNavigated) {
            if (uExitID)
                Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_NAVIGATE);
            else
                Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
        }

        if (bToggled) {
            m_bIsOn ^= 1;
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_VALUE_CHANGE);
            m_uFlags = GetFlags() | 0x80;
            if (GetFlag(0x80) == true) {
                Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                                       ASURA_GUIMENU_TYPEID_WIDGET_CHECKBOX, m_bIsOn);
                m_xConsoleVar.SetBoolValue(m_bIsOn);
            }
        }
    } else {
        uButtonsTrapped = Asura_GUIMenu_Widget_Base::ProcessInputActivity(xInput);
    }

    return uButtonsTrapped;
}

bool Asura_GUIMenu_Widget_CheckBox::OnInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    Asura_GUIMenu_Widget_Base::OnInit(pxMessage);
    m_xConsoleVar.GetBoolValue(m_bIsOn);
    Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_REQUEST,
                                           ASURA_GUIMENU_TYPEID_WIDGET_CHECKBOX, 0);
    return true;
}

bool Asura_GUIMenu_Widget_CheckBox::OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (GetFlag(0x40) == true) {
        Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                               ASURA_GUIMENU_TYPEID_WIDGET_CHECKBOX, m_bIsOn);
        m_xConsoleVar.SetBoolValue(m_bIsOn);
    }
    return true;
}

bool Asura_GUIMenu_Widget_CheckBox::OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bHandled = false;
    if (pxMessage->uFromID != m_uHashID) {
        if (pxMessage->WidgetType == ASURA_GUIMENU_TYPEID_WIDGET_CHECKBOX) {
            m_bIsOn = pxMessage->uData != 0;
            m_xConsoleVar.SetBoolValue(m_bIsOn);
        }
        bHandled = true;
    }
    return bHandled;
}

bool Asura_GUIMenu_Widget_CheckBox::OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bHandled = false;
    if (pxMessage->uFromID != m_uHashID) {
        Asura_GUIMenu_MessagePump::PostMessage(pxMessage->uFromID, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                               ASURA_GUIMENU_TYPEID_WIDGET_CHECKBOX, m_bIsOn);
        bHandled = true;
    }
    return bHandled;
}

bool Asura_GUIMenu_Widget_CheckBox::OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bToggled = false;
    if (pxMessage->uData == (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT) && !(m_uCheckboxFlags & 1))
        bToggled = true;
    else if (pxMessage->uData == (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK))
        bToggled = true;

    if (bToggled) {
        m_bIsOn ^= 1;
        Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_ACCEPT);
    }
    m_uFlags = GetFlags() | 0x80;
    if (GetFlag(0x80) == true) {
        Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                               ASURA_GUIMENU_TYPEID_WIDGET_CHECKBOX, m_bIsOn);
        m_xConsoleVar.SetBoolValue(m_bIsOn);
    }
    return true;
}

bool Asura_GUIMenu_Widget_CheckBox::OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_ON;
    return true;
}

bool Asura_GUIMenu_Widget_CheckBox::OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF;
    return true;
}

bool Asura_GUIMenu_Widget_CheckBox::OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage)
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

void Asura_GUIMenu_Widget_CheckBox::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                                        unsigned int uChunkVersion)
{
    Asura_GUIMenu_Widget_Base::ReadFromChunkStream(xStream, pxParent, 0xffffffff);
    ReadAllChildObjects(xStream, this);
    if (uChunkVersion >= 1)
        m_xConsoleVar.ReadFromChunkStream(xStream);
    if (uChunkVersion >= 2)
        xStream >> m_uCheckboxFlags;
}

void Asura_GUIMenu_Widget_CheckBox::SetupDefaultElements()
{
}
