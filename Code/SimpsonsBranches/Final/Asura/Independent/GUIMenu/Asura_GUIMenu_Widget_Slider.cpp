// GUI slider widget: a 0..1 position along its path element. While editing, left / right step it (by the step, or by
// elapsed time for a continuous slider; auto-repeat), accept or back leave editing, and a pointer can drag it. Value is
// mirrored into its console variable (scaled to the variable's limits) and broadcast as a percentage (message 1, widget
// type 2003), with an optional editing sound whose volume can follow the position.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Widget_Slider.h"
#include "Asura_GUIMenu_Element_Path.h"
#include "Asura_GUIMenu_Input.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_GUIMenu_Audio.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_CommandConsole_VarRepository.h"
#include "Asura_Camera.h"
#include "Asura_RGBA_Packing.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_Widget_Slider::Asura_GUIMenu_Widget_Slider()
    : m_pxPath(0), m_fPosition(0.0f), m_fOldPosition(0.0f), m_fTimeElapsed(0.0f), m_fStep(0.0f), m_uEditingAudioHash(0),
      m_uSliderFlags(0), m_hAudio(-1), m_fConsoleVarLowerLimit(0.0f), m_fConsoleVarUpperLimit(1.0f), m_bCursorDrag(false),
      m_uButtonRepeatPhase(0), m_fCurrentRepeatDelay(0.0f), m_fInitialRepeatDelay(0.3f), m_fSecondaryRepeatDelay(0.1f)
{
    m_uType = ASURA_GUIMENU_TYPEID_WIDGET_SLIDER;
}

Asura_GUIMenu_Widget_Slider::~Asura_GUIMenu_Widget_Slider()
{
}

inline void Asura_GUIMenu_Widget_Slider::StopEditingAudio()
{
    if (m_hAudio != -1) {
        Asura_Sound_Event_System::Stop(m_hAudio);
        m_hAudio = -1;
    }
}

inline void Asura_GUIMenu_Widget_Slider::SetConsoleVar() const
{
    if (!m_xConsoleVar.IsBlank()) {
        float fRange = m_fConsoleVarUpperLimit - m_fConsoleVarLowerLimit;
        m_xConsoleVar.SetFloatValue(m_fConsoleVarLowerLimit + m_fPosition * fRange);
    }
}

inline void Asura_GUIMenu_Widget_Slider::SetSliderFromCursorPos(const Asura_Vector_2 &xPos)
{
    if (m_pxPath) {
        m_fPosition = m_pxPath->GetPathValueNearestPosition(xPos);
        SetConsoleVar();
    }
}

void Asura_GUIMenu_Widget_Slider::Update(float fElapsedTime)
{
    unsigned int u;
    Asura_GUIMenu_Root::Update(fElapsedTime);
    m_fTimeElapsed = fElapsedTime;

    switch (m_uCurrentState) {
    case ASURA_GUIMENU_WIDGET_STATE_ROLL_ON:
        if ((m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_POINTER_EDIT) && !m_bCursorDrag)
            m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_EDITING;
        else
            m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_HILIGHTED;
        break;
    case ASURA_GUIMENU_WIDGET_STATE_CLICKED:
        m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_HILIGHTED;
        break;
    case ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF:
        m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_DEFAULT;
        break;
    case ASURA_GUIMENU_WIDGET_STATE_EDITING:
        if (m_hAudio != -1 && (m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_VOLUME_FOLLOWS_POSITION) && !Asura_Sound_Event_System::IsLooping(m_hAudio) &&
            (m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_LOOPING_EDIT_SOUND)) {
            if (Asura_Sound_Event_System::IsPlaying(m_hAudio)) {
                Asura_Sound_Event_System::SetVolumeScale(m_hAudio, m_fPosition);
            } else {
                StopEditingAudio();
                PlayEditingAudio();
            }
        }
        break;
    }

    for (u = 0; u < m_uContainerPartsCount; u++)
        m_ppxContainerParts[u]->Update(fElapsedTime);

    if (m_pxPath) {
        m_pxPath->SetCurrentPathValue(m_fPosition);
        if (m_fOldPosition != m_fPosition && GetFlag(0x80) == true)
            Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                                   ASURA_GUIMENU_TYPEID_WIDGET_SLIDER, RoundToInt(100.0f * m_fPosition));
        m_fOldPosition = m_fPosition;
    }
}

void Asura_GUIMenu_Widget_Slider::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Widget_Base::Copy(pxSource);
    const Asura_GUIMenu_Widget_Slider *pxSourceSlider = (const Asura_GUIMenu_Widget_Slider *)pxSource;
    m_uEditingAudioHash = pxSourceSlider->m_uEditingAudioHash;
    m_uSliderFlags = pxSourceSlider->m_uSliderFlags;
    m_fStep = pxSourceSlider->m_fStep;
    m_xConsoleVar.Copy(&pxSourceSlider->m_xConsoleVar);
}

unsigned int Asura_GUIMenu_Widget_Slider::ProcessInputActivity(const Asura_GUIMenu_Input &xInput)
{
    unsigned int uButtonsTrapped = 0;
    unsigned int uButtons = xInput.m_uButtonPresses;
    float fStep;
    bool bStep;
    if (0.0f == m_fStep) {
        fStep = m_fTimeElapsed;
        bStep = false;
    } else {
        fStep = m_fStep;
        bStep = true;
    }
    Asura_GUIMenu_Widget_State eCurrentWidgetState = m_uCurrentState;

    if (eCurrentWidgetState == ASURA_GUIMENU_WIDGET_STATE_EDITING) {
        bool bExitEditing = false;
        if (xInput.m_bUseCursor && (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK)) && (m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_POINTER_EDIT) && m_pxPath &&
            m_pxPath->ContainsPos(xInput.m_xCursorPos)) {
            m_bCursorDrag = true;
            uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK);
        }

        if (m_bCursorDrag) {
            if (xInput.m_bUseCursor && (uButtons & (1u << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK_HELD)) && m_pxPath) {
                SetSliderFromCursorPos(xInput.m_xCursorPos);
            } else if (m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_POINTER_EDIT) {
                m_bCursorDrag = false;
            } else {
                bExitEditing = true;
            }
        } else {
            bool bLeft = (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_LEFT_HELD)) != 0;
            bool bRight = (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_RIGHT_HELD)) != 0;
            if (bLeft)
                uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_LEFT_HELD);
            if (bRight)
                uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_RIGHT_HELD);
            if (!HandleInputAutoRepeat(bLeft | bRight)) {
                bLeft = false;
                bRight = false;
            }

            if (bLeft) {
                m_fPosition -= fStep;
                if (m_fPosition < 0.0f) {
                    m_fPosition = 0.0f;
                    bStep = false;
                }
                SetConsoleVar();
                if (bStep && !(m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_LOOPING_EDIT_SOUND))
                    PlayEditingAudio();
            } else if (bRight) {
                m_fPosition += fStep;
                if (m_fPosition > 1.0f) {
                    m_fPosition = 1.0f;
                    bStep = false;
                }
                SetConsoleVar();
                if (bStep && !(m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_LOOPING_EDIT_SOUND))
                    PlayEditingAudio();
            } else if ((uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT)) || (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CANCEL))) {
                if (!(m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_POINTER_EDIT)) {
                    bExitEditing = true;
                    if (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT)) {
                        uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT);
                        Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_ACCEPT);
                    } else {
                        uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CANCEL);
                        Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_CANCEL);
                    }
                }
            }

            if (m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_POINTER_EDIT) {
                bool bNavigated = false;
                unsigned int uExitID = 0;
                if (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_UP)) {
                    uExitID = GetNavExitID(ASURA_GUIMENU_UI_NAV_EXIT_UP);
                    bNavigated = true;
                } else if (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_DOWN)) {
                    uExitID = GetNavExitID(ASURA_GUIMENU_UI_NAV_EXIT_DOWN);
                    bNavigated = true;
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
            }
        }

        if (bExitEditing) {
            m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_HILIGHTED;
            SetConsoleVar();
            StopEditingAudio();
            m_bCursorDrag = false;
        }
    } else {
        uButtonsTrapped = ProcessNavigationInput(uButtons);
        bool bStartEditing = false;
        if (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT)) {
            if (eCurrentWidgetState != ASURA_GUIMENU_WIDGET_STATE_DISABLED) {
                m_bCursorDrag = false;
                uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT);
                bStartEditing = true;
            }
        } else if (xInput.m_bUseCursor && (uButtons & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK)) && m_pxPath &&
                   m_pxPath->ContainsPos(xInput.m_xCursorPos)) {
            bStartEditing = true;
            m_bCursorDrag = true;
            uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK);
            SetSliderFromCursorPos(xInput.m_xCursorPos);
        }
        if (bStartEditing) {
            m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_EDITING;
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_ACCEPT);
            if (m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_LOOPING_EDIT_SOUND)
                PlayEditingAudio();
        }
    }
    return uButtonsTrapped;
}

bool Asura_GUIMenu_Widget_Slider::HandleInputAutoRepeat(bool bButtonDown)
{
    if (bButtonDown == true) {
        switch (m_uButtonRepeatPhase) {
        case 1:
            m_fCurrentRepeatDelay -= m_fTimeElapsed;
            if (m_fCurrentRepeatDelay < 0.0f) {
                m_uButtonRepeatPhase++;
                m_fCurrentRepeatDelay += m_fSecondaryRepeatDelay;
            } else {
                bButtonDown = false;
            }
            break;
        case 2:
            m_fCurrentRepeatDelay -= m_fTimeElapsed;
            if (m_fCurrentRepeatDelay < 0.0f)
                m_fCurrentRepeatDelay += m_fSecondaryRepeatDelay;
            else
                bButtonDown = false;
            break;
        default:
            m_uButtonRepeatPhase++;
            m_fCurrentRepeatDelay = m_fInitialRepeatDelay;
            break;
        }
    } else {
        m_uButtonRepeatPhase = 0;
        m_fCurrentRepeatDelay = 0.0f;
    }
    return bButtonDown;
}

void Asura_GUIMenu_Widget_Slider::PlayEditingAudio()
{
    if (m_uEditingAudioHash) {
        Asura_Sound_Event *pxEvent = Asura_Sound_Event_Storage::s_xHandler.FindEvent(m_uEditingAudioHash);
        if (pxEvent) {
            Asura_Vector_3 xPos = Asura_Camera::GetPosition();
            if (m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_LOOPING_EDIT_SOUND) {
                if (m_hAudio == -1) {
                    Asura_Sound_Event_System::PlayEvent(pxEvent, &m_hAudio, &xPos, 1.0f);
                    if (m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_VOLUME_FOLLOWS_POSITION)
                        Asura_Sound_Event_System::SetVolumeScale(m_hAudio, m_fPosition);
                }
            } else {
                int hTemp = -1;
                Asura_Sound_Event_System::PlayEvent(pxEvent, &hTemp, &xPos, 1.0f);
                if ((m_uSliderFlags & ASURA_GUIMENU_SLIDER_FLAG_VOLUME_FOLLOWS_POSITION) && hTemp != -1)
                    Asura_Sound_Event_System::SetVolumeScale(hTemp, m_fPosition);
                if (hTemp != -1)
                    Asura_Sound_Event_System::FinishedWithHandle(hTemp);
            }
        }
    }
}

inline void Asura_GUIMenu_Widget_Slider::InitFromConsoleVar()
{
    if (!m_xConsoleVar.IsBlank()) {
        float fInitVal;
        m_xConsoleVar.GetFloatValue(fInitVal);
        Asura_CommandConsole_VarRepository::Var *pxVar =
            Asura_CommandConsole_VarRepository::Find(m_xConsoleVar.m_xConsoleVarName.Buffer);
        if (pxVar) {
            m_fConsoleVarLowerLimit = pxVar->m_xData.fLowerLimit;
            m_fConsoleVarUpperLimit = pxVar->m_xData.fUpperLimit;
        }
        float fRange = m_fConsoleVarUpperLimit - m_fConsoleVarLowerLimit;
        m_fPosition = (fInitVal - m_fConsoleVarLowerLimit) / fRange;
    }
}

bool Asura_GUIMenu_Widget_Slider::OnInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    Asura_GUIMenu_Widget_Base::OnInit(pxMessage);
    InitFromConsoleVar();
    Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_REQUEST,
                                           ASURA_GUIMENU_TYPEID_WIDGET_SLIDER, 0);
    return true;
}

bool Asura_GUIMenu_Widget_Slider::OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (GetFlag(0x40) == true) {
        Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                               ASURA_GUIMENU_TYPEID_WIDGET_SLIDER, RoundToInt(100.0f * m_fPosition));
        SetConsoleVar();
    }
    return true;
}

bool Asura_GUIMenu_Widget_Slider::OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bHandled = false;
    if (pxMessage->uFromID != m_uHashID) {
        if (pxMessage->WidgetType == ASURA_GUIMENU_TYPEID_WIDGET_SLIDER) {
            m_fPosition = (float)pxMessage->uData / 100.0f;
            SetConsoleVar();
        }
        bHandled = true;
    }
    return bHandled;
}

bool Asura_GUIMenu_Widget_Slider::OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bHandled = false;
    if (pxMessage->uFromID != m_uHashID) {
        Asura_GUIMenu_MessagePump::PostMessage(pxMessage->uFromID, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                               ASURA_GUIMENU_TYPEID_WIDGET_SLIDER, RoundToInt(100.0f * m_fPosition));
        bHandled = true;
    }
    return bHandled;
}

bool Asura_GUIMenu_Widget_Slider::OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

bool Asura_GUIMenu_Widget_Slider::OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_ON;
    return true;
}

bool Asura_GUIMenu_Widget_Slider::OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF;
    return true;
}

bool Asura_GUIMenu_Widget_Slider::OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage)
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

inline void Asura_GUIMenu_Widget_Slider::SetActivePathFromHash(unsigned int uHashActivePath)
{
    for (unsigned int u = 0; u < m_uContainerPartsCount; u++) {
        if (m_ppxContainerParts[u]->m_uHashID == uHashActivePath && m_ppxContainerParts[u]->GetType() == ASURA_GUIMENU_TYPEID_ELEMENT_PATH) {
            m_pxPath = (Asura_GUIMenu_Element_Path *)m_ppxContainerParts[u];
            break;
        }
    }
}

void Asura_GUIMenu_Widget_Slider::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject,
                                                      unsigned int uChunkVersion)
{
    Asura_GUIMenu_Widget_Base::ReadFromChunkStream(xStream, pxParentObject, 0xffffffff);
    ReadAllChildObjects(xStream, this);
    unsigned int uHashActivePath;
    xStream >> uHashActivePath;
    SetActivePathFromHash(uHashActivePath);
    if (uChunkVersion >= 1) {
        xStream >> m_fStep;
        xStream >> m_uEditingAudioHash;
        xStream >> m_uSliderFlags;
    }
    if (uChunkVersion >= 2)
        m_xConsoleVar.ReadFromChunkStream(xStream);
}

void Asura_GUIMenu_Widget_Slider::SetupDefaultElements()
{
}
