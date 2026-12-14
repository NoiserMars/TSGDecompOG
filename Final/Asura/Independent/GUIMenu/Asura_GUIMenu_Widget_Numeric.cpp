// GUI numeric widget: edits a value between a min and a max in steps. While editing, left / right (auto-repeat) or a
// pointer click on the decrement / increment image steps it and flashes that image. The value is mirrored into its
// console variable, shown in its feedback text (as an integer or with a chosen precision), and broadcast as a data
// change (widget type 2009) scaled by 100 or 1000. Unbounded range (+/-FLT_MAX) accepts any step; a stored max of
// INT_MIN reads as 2147483648.
// NOTE: this file is built without file-level deferred inlining, so OnInit calls the later InitFromConsoleVar instead
// of inlining it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Widget_Numeric.h"
#include "Asura_GUIMenu_Element_Image.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_GUIMenu_Input.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_CommandConsole_VarRepository.h"
#include "Asura_RoundToInt.h"
#include "Asura_String.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static inline unsigned int ColourToUInt(const Asura_RGBA &xColour)
{
    unsigned int uColour = RoundToInt(255.0f * xColour.m_fR) << 8;
    uColour += RoundToInt(255.0f * xColour.m_fG);
    uColour <<= 8;
    uColour += RoundToInt(255.0f * xColour.m_fB);
    uColour <<= 8;
    uColour += RoundToInt(255.0f * xColour.m_fA);
    return uColour;
}

static inline bool IsStringBlank(const char *szString)
{
    return szString ? szString[0] == '\0' : true;
}

Asura_GUIMenu_Widget_Numeric::Asura_GUIMenu_Widget_Numeric()
    : m_fElapsedTime(0.0f), m_uButtonRepeatPhase(0), m_fCurrentRepeatDelay(0.0f), m_fInitialRepeatDelay(0.5f),
      m_fSecondaryRepeatDelay(0.2f), m_fCurrentValue(0.0f), m_fMinValue(0.0f), m_fMaxValue(1.0f), m_fStepValue(0.0f),
      m_fDecFlashTimerCountdown(0.0f), m_fIncFlashTimerCountdown(0.0f), m_fFlashTimerStartVal(0.1f), m_pxDecImage(0),
      m_pxIncImage(0), m_pxFeedbackText(0), m_bDisplayAsInteger(false), m_uFloatingPointPrecision(3), m_uNumericFlags(4),
      m_uClickState(0)
{
    m_uType = ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC;
    m_xFlashColour.m_fR = 1.0f;
    m_xFlashColour.m_fG = 1.0f;
    m_xFlashColour.m_fB = 1.0f;
    m_xFlashColour.m_fA = 1.0f;
}

Asura_GUIMenu_Widget_Numeric::~Asura_GUIMenu_Widget_Numeric()
{
}

void Asura_GUIMenu_Widget_Numeric::Render(unsigned int uState)
{
    unsigned int uDecColBackup = 0xffffffff;
    unsigned int uIncColBackup = 0xffffffff;

    if (m_pxDecImage) {
        uDecColBackup = ColourToUInt(m_pxDecImage->GetColour());
        if (m_fDecFlashTimerCountdown > 0.0f) {
            Asura_RGBA xColour = m_xFlashColour;
            m_pxDecImage->SetColour(&xColour);
        }
    }

    if (m_pxIncImage) {
        uIncColBackup = ColourToUInt(m_pxIncImage->GetColour());
        if (m_fIncFlashTimerCountdown > 0.0f) {
            Asura_RGBA xColour = m_xFlashColour;
            m_pxIncImage->SetColour(&xColour);
        }
    }

    Asura_GUIMenu_Widget_Base::Render(uState);

    if (m_pxDecImage)
        m_pxDecImage->SetColour(uDecColBackup);
    if (m_pxIncImage)
        m_pxIncImage->SetColour(uIncColBackup);
}

inline void Asura_GUIMenu_Widget_Numeric::UpdateFlashingElements()
{
    if (m_fDecFlashTimerCountdown > 0.0f)
        m_fDecFlashTimerCountdown -= m_fElapsedTime;
    if (m_fIncFlashTimerCountdown > 0.0f)
        m_fIncFlashTimerCountdown -= m_fElapsedTime;
}

void Asura_GUIMenu_Widget_Numeric::Update(float fElapsedTime)
{
    unsigned int u;

    Asura_GUIMenu_Root::Update(fElapsedTime);

    if (m_uNumericFlags & 2)
        m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_EDITING;

    m_fElapsedTime = fElapsedTime;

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

    for (u = 0; u < m_uContainerPartsCount; u++)
        m_ppxContainerParts[u]->Update(fElapsedTime);

    UpdateFlashingElements();

    // Updates the feedback text.
    if (m_pxFeedbackText) {
        wchar_t awszText[64];
        if (m_bDisplayAsInteger) {
            if (m_uNumericFlags & 1) {
                int iValue = 0;
                m_xConsoleVar.GetIntValue(iValue);
                m_fCurrentValue = (float)iValue;
            }
            Asura_PrintfToBfr(awszText, L"%d", 64, true, RoundToInt(m_fCurrentValue));
        } else {
            if (m_uNumericFlags & 1)
                m_xConsoleVar.GetFloatValue(m_fCurrentValue);
            wchar_t awszFormat[16];
            Asura_PrintfToBfr(awszFormat, L"%c2.%df", 16, true, L'%', m_uFloatingPointPrecision);
            Asura_PrintfToBfr(awszText, awszFormat, 256, true, m_fCurrentValue);
        }
        m_pxFeedbackText->SetText(awszText);
    }
}

inline void Asura_GUIMenu_Widget_Numeric::SetMinAndMaxValue(float fMinValue, float fMaxValue)
{
    m_fMinValue = fMinValue < fMaxValue ? fMinValue : fMaxValue;
    m_fMaxValue = fMinValue > fMaxValue ? fMinValue : fMaxValue;
}

inline void Asura_GUIMenu_Widget_Numeric::SetStepValue(float fStepValue)
{
    if (GetMaximumValue() == 3.402823466e+38F || GetMinimumValue() == -3.402823466e+38F)
        m_fStepValue = fStepValue;
    else if (fStepValue <= GetMaximumValue() - GetMinimumValue())
        m_fStepValue = fStepValue;
}

inline void Asura_GUIMenu_Widget_Numeric::SetFeedbackTextFloatingPointPrecision(unsigned int uPrecision)
{
    if (uPrecision < 6)
        m_uFloatingPointPrecision = uPrecision;
}

inline void Asura_GUIMenu_Widget_Numeric::SetFlashTime(float fFlashTime)
{
    m_fFlashTimerStartVal = fFlashTime;
}

inline void Asura_GUIMenu_Widget_Numeric::SetNumericFlags(unsigned int uFlags)
{
    m_uNumericFlags = uFlags;
}

inline void Asura_GUIMenu_Widget_Numeric::SetFeedbackTextElement(Asura_GUIMenu_Element_Text *pxFeedbackText)
{
    unsigned int u;
    bool bFound = false;
    for (u = 0; u < GetContainerCount(); u++) {
        if (pxFeedbackText == GetContainerItem(u)) {
            bFound = true;
            break;
        }
    }
    if (bFound == true)
        m_pxFeedbackText = pxFeedbackText;
}

inline void Asura_GUIMenu_Widget_Numeric::SetDecrementImage(Asura_GUIMenu_Element_Image *pxDecImage)
{
    unsigned int u;
    bool bFound = false;
    for (u = 0; u < GetContainerCount(); u++) {
        if (pxDecImage == GetContainerItem(u)) {
            bFound = true;
            break;
        }
    }
    if (bFound == true)
        m_pxDecImage = pxDecImage;
}

inline void Asura_GUIMenu_Widget_Numeric::SetIncrementImage(Asura_GUIMenu_Element_Image *pxIncImage)
{
    unsigned int u;
    bool bFound = false;
    for (u = 0; u < GetContainerCount(); u++) {
        if (pxIncImage == GetContainerItem(u)) {
            bFound = true;
            break;
        }
    }
    if (bFound == true)
        m_pxIncImage = pxIncImage;
}

void Asura_GUIMenu_Widget_Numeric::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Widget_Base::Copy(pxSource);

    const Asura_GUIMenu_Widget_Numeric *pxSourceNumeric = (const Asura_GUIMenu_Widget_Numeric *)pxSource;

    SetMinAndMaxValue(pxSourceNumeric->m_fMinValue, pxSourceNumeric->m_fMaxValue);
    SetStepValue(pxSourceNumeric->m_fStepValue);
    SetFeedbackTextFloatingPointPrecision(pxSourceNumeric->m_uFloatingPointPrecision);
    SetFlashTime(pxSourceNumeric->m_fFlashTimerStartVal);
    m_xConsoleVar.Copy(&pxSourceNumeric->m_xConsoleVar);
    SetNumericFlags(pxSourceNumeric->m_uNumericFlags);

    unsigned int u;
    Asura_GUIMenu_Root *pxOrgItem;
    Asura_GUIMenu_Root *pxCopyItem;

    if (pxSourceNumeric->m_pxFeedbackText) {
        unsigned int uHashFeedbackTextID = pxSourceNumeric->m_pxFeedbackText->m_uHashID;
        for (u = 0; u < pxSourceNumeric->GetContainerCount(); u++) {
            pxOrgItem = pxSourceNumeric->GetContainerItem(u);
            if (uHashFeedbackTextID == pxOrgItem->m_uHashID) {
                pxCopyItem = GetContainerItem(u);
                SetFeedbackTextElement((Asura_GUIMenu_Element_Text *)pxCopyItem);
            }
        }
    }

    if (pxSourceNumeric->m_pxDecImage) {
        unsigned int uHashID = pxSourceNumeric->m_pxDecImage->m_uHashID;
        for (u = 0; u < pxSourceNumeric->GetContainerCount(); u++) {
            pxOrgItem = pxSourceNumeric->GetContainerItem(u);
            if (uHashID == pxOrgItem->m_uHashID) {
                pxCopyItem = GetContainerItem(u);
                SetDecrementImage((Asura_GUIMenu_Element_Image *)pxCopyItem);
            }
        }
    }

    if (pxSourceNumeric->m_pxIncImage) {
        unsigned int uHashID = pxSourceNumeric->m_pxIncImage->m_uHashID;
        for (u = 0; u < pxSourceNumeric->GetContainerCount(); u++) {
            pxOrgItem = pxSourceNumeric->GetContainerItem(u);
            if (uHashID == pxOrgItem->m_uHashID) {
                pxCopyItem = GetContainerItem(u);
                SetIncrementImage((Asura_GUIMenu_Element_Image *)pxCopyItem);
            }
        }
    }
}

inline void Asura_GUIMenu_Widget_Numeric::SubstractStep()
{
    m_fCurrentValue -= GetStepValue();
    if (m_fCurrentValue < GetMinimumValue())
        m_fCurrentValue = GetMinimumValue();
}

inline void Asura_GUIMenu_Widget_Numeric::AddStep()
{
    m_fCurrentValue += GetStepValue();
    if (m_fCurrentValue > GetMaximumValue())
        m_fCurrentValue = GetMaximumValue();
}

inline void Asura_GUIMenu_Widget_Numeric::SetConsoleVar() const
{
    Asura_CommandConsole_VarRepository::Var *pxVar =
        Asura_CommandConsole_VarRepository::Find(m_xConsoleVar.m_xConsoleVarName.Buffer);
    if (pxVar) {
        if (pxVar->m_eType == Asura_CommandConsole_VarRepository::Var::TYPE_INT)
            m_xConsoleVar.SetIntValue((int)m_fCurrentValue);
        else if (pxVar->m_eType == Asura_CommandConsole_VarRepository::Var::TYPE_FLOAT)
            m_xConsoleVar.SetFloatValue(m_fCurrentValue);
    }
}

inline void Asura_GUIMenu_Widget_Numeric::StartDecrementFlash()
{
    m_fDecFlashTimerCountdown = m_fFlashTimerStartVal;
}

inline void Asura_GUIMenu_Widget_Numeric::StartIncrementFlash()
{
    m_fIncFlashTimerCountdown = m_fFlashTimerStartVal;
}

unsigned int Asura_GUIMenu_Widget_Numeric::ProcessInputActivity(const Asura_GUIMenu_Input &xInput)
{
    unsigned int uButtonsTrapped = 0;
    unsigned int uButtonPresses = xInput.m_uButtonPresses;
    Asura_GUIMenu_Widget_State eCurrentWidgetState = m_uCurrentState;
    bool bRightPressed = false;
    bool bLeftPressed = false;

    if (eCurrentWidgetState == ASURA_GUIMENU_WIDGET_STATE_EDITING) {
        bLeftPressed = (uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_LEFT_HELD)) != 0;
        bRightPressed = (uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_RIGHT_HELD)) != 0;
        if (bLeftPressed)
            uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_LEFT_HELD);
        if (bRightPressed)
            uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_RIGHT_HELD);

        if ((uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT)) ||
            (uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CANCEL))) {
            if (!(m_uNumericFlags & 2)) {
                m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_HILIGHTED;
                if (uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT))
                    uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT);
                else
                    uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CANCEL);
            }
        }
    } else {
        uButtonsTrapped = ProcessNavigationInput(uButtonPresses);
        if ((uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT)) &&
            eCurrentWidgetState != ASURA_GUIMENU_WIDGET_STATE_DISABLED) {
            m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_EDITING;
            uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT);
        }
    }

    if (xInput.m_bUseCursor && (uButtonPresses & (1u << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK_HELD))) {
        if (m_uClickState) {
            uButtonsTrapped |= (1u << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK_HELD);
            bRightPressed = m_bClickOnInc;
            bLeftPressed = m_bClickOnDec;
        } else if (uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK)) {
            if (m_pxDecImage && m_pxDecImage->ContainsPos(xInput.m_xCursorPos)) {
                uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK);
                m_bClickOnDec = true;
                bLeftPressed = m_bClickOnDec;
            } else if (m_pxIncImage && m_pxIncImage->ContainsPos(xInput.m_xCursorPos)) {
                uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_CLICK);
                m_bClickOnInc = true;
                bRightPressed = m_bClickOnInc;
            }
        }
    } else {
        m_uClickState = 0;
    }

    if (!HandleInputAutoRepeat(bLeftPressed | bRightPressed)) {
        bLeftPressed = false;
        bRightPressed = false;
    }

    if (bLeftPressed) {
        SubstractStep();
        SetConsoleVar();
        StartDecrementFlash();
    } else if (bRightPressed) {
        AddStep();
        SetConsoleVar();
        StartIncrementFlash();
    }

    return uButtonsTrapped;
}

bool Asura_GUIMenu_Widget_Numeric::HandleInputAutoRepeat(bool bButtonDown)
{
    bool bRetVal = bButtonDown;
    if (bButtonDown == true) {
        switch (m_uButtonRepeatPhase) {
        case 1:
            m_fCurrentRepeatDelay -= m_fElapsedTime;
            if (m_fCurrentRepeatDelay < 0.0f) {
                m_uButtonRepeatPhase++;
                m_fCurrentRepeatDelay += m_fSecondaryRepeatDelay;
            } else {
                bRetVal = false;
            }
            break;
        case 2:
            m_fCurrentRepeatDelay -= m_fElapsedTime;
            if (m_fCurrentRepeatDelay < 0.0f)
                m_fCurrentRepeatDelay += m_fSecondaryRepeatDelay;
            else
                bRetVal = false;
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
    return bRetVal;
}

bool Asura_GUIMenu_Widget_Numeric::OnInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    Asura_GUIMenu_Widget_Base::OnInit(pxMessage);
    InitFromConsoleVar();
    Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_REQUEST,
                                           ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, 0);
    return true;
}

bool Asura_GUIMenu_Widget_Numeric::OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (GetFlag(0x40) == true) {
        SetConsoleVar();
        Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                               ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, RoundToInt(100.0f * m_fCurrentValue));
    }
    return true;
}

bool Asura_GUIMenu_Widget_Numeric::OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bHandled = false;
    if (pxMessage->uFromID != m_uHashID) {
        if (pxMessage->WidgetType == ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC && (pxMessage->uActionType >> 16) == 1) {
            m_fCurrentValue = (float)pxMessage->uData;
            SetConsoleVar();
        }
        bHandled = true;
    }
    return bHandled;
}

bool Asura_GUIMenu_Widget_Numeric::OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bHandled = false;
    if (pxMessage->uFromID != m_uHashID) {
        Asura_GUIMenu_MessagePump::PostMessage(pxMessage->uFromID, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                               ASURA_GUIMENU_TYPEID_WIDGET_NUMERIC, RoundToInt(1000.0f * m_fCurrentValue));
        bHandled = true;
    }
    return bHandled;
}

bool Asura_GUIMenu_Widget_Numeric::OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

bool Asura_GUIMenu_Widget_Numeric::OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_ON;
    return true;
}

bool Asura_GUIMenu_Widget_Numeric::OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF;
    return true;
}

bool Asura_GUIMenu_Widget_Numeric::OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage)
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

void Asura_GUIMenu_Widget_Numeric::SetupDefaultElements()
{
}

inline void Asura_GUIMenu_Widget_Numeric::SetFeedbackTextAsInteger()
{
    m_bDisplayAsInteger = true;
}

inline void Asura_GUIMenu_Widget_Numeric::SetFeedbackTextAsFloatingPoint()
{
    m_bDisplayAsInteger = false;
}

void Asura_GUIMenu_Widget_Numeric::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject,
                                                       unsigned int uChunkVersion)
{
    Asura_GUIMenu_Widget_Base::ReadFromChunkStream(xStream, pxParentObject, 0xffffffff);

    ReadAllChildObjects(xStream, this);

    float fMax = 0.0f;
    xStream >> fMax;
    if (fMax == -2147483648.0f)
        fMax = 2147483648.0f;
    float fMin = 0.0f;
    xStream >> fMin;
    SetMinAndMaxValue(fMin, fMax);

    float fTemp = 0.0f;
    xStream >> fTemp;
    SetStepValue(fTemp);

    xStream >> m_xFlashColour.m_fR;
    xStream >> m_xFlashColour.m_fG;
    xStream >> m_xFlashColour.m_fB;
    xStream >> m_xFlashColour.m_fA;

    xStream >> m_fFlashTimerStartVal;

    unsigned int uDisplayAsInt;
    xStream >> uDisplayAsInt;
    if (uDisplayAsInt == 1)
        SetFeedbackTextAsInteger();
    else
        SetFeedbackTextAsFloatingPoint();

    unsigned int uPrecision;
    xStream >> uPrecision;
    SetFeedbackTextFloatingPointPrecision(uPrecision);

    unsigned int uHashDecImage = 0;
    unsigned int uHashIncImage = 0;
    unsigned int uHashTextFeedback = 0;
    xStream >> uHashDecImage;
    xStream >> uHashIncImage;
    xStream >> uHashTextFeedback;

    Asura_GUIMenu_Root *pxTempRoot;
    if (uHashDecImage) {
        pxTempRoot = FindContainerItemByID(uHashDecImage);
        SetDecrementImage((Asura_GUIMenu_Element_Image *)pxTempRoot);
    }
    if (uHashIncImage) {
        pxTempRoot = FindContainerItemByID(uHashIncImage);
        SetIncrementImage((Asura_GUIMenu_Element_Image *)pxTempRoot);
    }
    if (uHashTextFeedback) {
        pxTempRoot = FindContainerItemByID(uHashTextFeedback);
        SetFeedbackTextElement((Asura_GUIMenu_Element_Text *)pxTempRoot);
    }

    if (uChunkVersion >= 1)
        m_xConsoleVar.ReadFromChunkStream(xStream);

    if (uChunkVersion >= 2) {
        xStream >> m_fInitialRepeatDelay;
        xStream >> m_fSecondaryRepeatDelay;
    }

    if (uChunkVersion >= 3)
        xStream >> m_uNumericFlags;

    if (uChunkVersion < 4)
        m_uNumericFlags |= 4;
}

void Asura_GUIMenu_Widget_Numeric::InitFromConsoleVar()
{
    if (!IsStringBlank(m_xConsoleVar.m_xConsoleVarName.Buffer)) {
        Asura_CommandConsole_VarRepository::Var *pxVar =
            Asura_CommandConsole_VarRepository::Find(m_xConsoleVar.m_xConsoleVarName.Buffer);
        if (pxVar) {
            if (pxVar->m_eType == Asura_CommandConsole_VarRepository::Var::TYPE_INT) {
                if (m_uNumericFlags & 4)
                    SetMinAndMaxValue((float)pxVar->m_xData.iLowerLimit, (float)pxVar->m_xData.iUpperLimit);
                int iValue;
                m_xConsoleVar.GetIntValue(iValue);
                m_fCurrentValue = (float)iValue;
            } else if (pxVar->m_eType == Asura_CommandConsole_VarRepository::Var::TYPE_FLOAT) {
                if (m_uNumericFlags & 4)
                    SetMinAndMaxValue(pxVar->m_xData.fLowerLimit, pxVar->m_xData.fUpperLimit);
                m_xConsoleVar.GetFloatValue(m_fCurrentValue);
            }
        }
    }
}
