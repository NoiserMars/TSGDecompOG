// GUI text list box widget. Shows the strings its population console command adds (one call per allowed entry, via
// the static AddTextElementCallback and s_pxThis) as a scrolling column of text elements. Up / down (auto-repeat) move
// the selection, scroll smoothly, flash the arrow images and broadcast the index (widget type 2005). The highlighted
// entry takes the flash colour, pulsing between half and full alpha.
// NOTE: this file is built without file-level deferred inlining.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Widget_TextListBox.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_GUIMenu_Element_Image.h"
#include "Asura_GUIMenu_Input.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_GUIMenu_Audio.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_Bounding_Rectangle.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Render.h"
#include "Asura_Timers.h"
#include "Asura_RoundToInt.h"
#include "Asura_String.h"
#include "Asura_Mem.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_Widget_TextListBox *Asura_GUIMenu_Widget_TextListBox::s_pxThis;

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

Asura_GUIMenu_Widget_TextListBox::Asura_GUIMenu_Widget_TextListBox()
    : m_fElapsedTime(0.0f), m_uButtonRepeatPhase(0), m_fCurrentRepeatDelay(0.0f), m_fInitialRepeatDelay(0.5f),
      m_fSecondaryRepeatDelay(0.2f), m_pxEntries(0), m_pxBoundingRects(0), m_pxDecImage(0), m_pxIncImage(0),
      m_fDecFlashTimerCountdown(0.0f), m_fIncFlashTimerCountdown(0.0f), m_fFlashTimerStartVal(0.1f), m_uEntryCount(0),
      m_uSelectedIndex(0xffffffff), m_uOldSelectedIndex(0xffffffff), m_fDisplayListOffsetY(0.0f),
      m_fDisplayTargetOffsetY(0.0f), m_fMoveDir(0.0f), m_uMaxAllowedEntries(0), m_uMaxDisplayedEntries(1),
      m_fEntryGapY(0.0f), m_fTextScrollRate(0.0f), m_uTextRenderFlags(0), m_bDirtyRect(false), m_bFadeUp(false),
      m_fFadeAmount(1.0f)
{
    m_uType = ASURA_GUIMENU_TYPEID_WIDGET_TEXTLISTBOX;
    m_xDims.width = 0.0f;
    m_xDims.height = 0.0f;
    m_xFlashColour.m_fR = 1.0f;
    m_xFlashColour.m_fG = 1.0f;
    m_xFlashColour.m_fB = 1.0f;
    m_xFlashColour.m_fA = 1.0f;
}

inline void Asura_GUIMenu_Widget_TextListBox::DeAllocateEntryList()
{
    if (m_pxEntries && m_pxBoundingRects) {
        m_uSelectedIndex = 0xffffffff;
        m_uEntryCount = 0;
        delete[] m_pxEntries;
        m_pxEntries = 0;
        delete[] m_pxBoundingRects;
        m_pxBoundingRects = 0;
    }
}

Asura_GUIMenu_Widget_TextListBox::~Asura_GUIMenu_Widget_TextListBox()
{
    DeAllocateEntryList();
}

void Asura_GUIMenu_Widget_TextListBox::Render(unsigned int uState)
{
    unsigned int i;
    Asura_RGBA xTempColour;
    Asura_RGBA xOldColour;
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
    Asura_Render::Platform_FlushDisplay();

    if (m_pxDecImage)
        m_pxDecImage->SetColour(uDecColBackup);
    if (m_pxIncImage)
        m_pxIncImage->SetColour(uIncColBackup);

    for (i = 0; i < m_uEntryCount; i++) {
        if (i == m_uSelectedIndex && m_uCurrentState == ASURA_GUIMENU_WIDGET_STATE_HILIGHTED) {
            xTempColour = m_pxEntries[i].GetColour();
            xOldColour = xTempColour;
            Asura_RGBA xNewColour = m_xFlashColour;
            xNewColour.m_fA = m_fFadeAmount;
            m_pxEntries[i].SetColour(xNewColour);

            if (m_uCurrentState == ASURA_GUIMENU_WIDGET_STATE_HILIGHTED) {
                if (m_bFadeUp) {
                    m_fFadeAmount += 0.5f * Asura_Timers::s_fFrameTime;
                    if (m_fFadeAmount >= 1.0f) {
                        m_fFadeAmount = 1.0f;
                        m_bFadeUp = false;
                    }
                } else {
                    m_fFadeAmount -= 0.5f * Asura_Timers::s_fFrameTime;
                    if (m_fFadeAmount <= 0.5f) {
                        m_fFadeAmount = 0.5f;
                        m_bFadeUp = true;
                    }
                }
            }
        }

        m_pxEntries[i].Render(uState, m_pxBoundingRects[i].MinX, m_pxBoundingRects[i].MinY, m_pxBoundingRects[i].MaxX,
                              m_pxBoundingRects[i].MaxY);

        if (i == m_uSelectedIndex && m_uCurrentState == ASURA_GUIMENU_WIDGET_STATE_HILIGHTED)
            m_pxEntries[i].SetColour(&xOldColour);
    }
}

inline void Asura_GUIMenu_Widget_TextListBox::ClearAllEntries()
{
    m_uSelectedIndex = 0xffffffff;
    m_uEntryCount = 0;
}

inline void Asura_GUIMenu_Widget_TextListBox::UpdateIcons()
{
    bool bDecHidden = false;
    bool bIncHidden = false;
    if (m_uSelectedIndex == 0)
        bDecHidden = true;
    if (m_uSelectedIndex >= m_uMaxAllowedEntries - 1)
        bIncHidden = true;
    if (m_pxDecImage)
        m_pxDecImage->ChangeFlag(0x100, bDecHidden);
    if (m_pxIncImage)
        m_pxIncImage->ChangeFlag(0x100, bIncHidden);
}

inline void Asura_GUIMenu_Widget_TextListBox::UpdateFlashingElements()
{
    if (m_fDecFlashTimerCountdown > 0.0f)
        m_fDecFlashTimerCountdown -= m_fElapsedTime;
    if (m_fIncFlashTimerCountdown > 0.0f)
        m_fIncFlashTimerCountdown -= m_fElapsedTime;
}

void Asura_GUIMenu_Widget_TextListBox::Update(float fElapsedTime)
{
    m_fElapsedTime = fElapsedTime;

    Asura_GUIMenu_Widget_Base::Update(fElapsedTime);

    m_uOldSelectedIndex = m_uSelectedIndex;

    ClearAllEntries();
    s_pxThis = this;

    char acBuffer[12];
    for (unsigned int u = 0; u < m_uMaxAllowedEntries; u++) {
        Asura_PrintfToBfr(acBuffer, "%u", 12, true, u);
        m_xPopulationFunction.Execute(acBuffer, AddTextElementCallback);
    }

    s_pxThis = 0;

    if (m_uEntryCount && m_uOldSelectedIndex != 0xffffffff)
        m_uSelectedIndex = m_uOldSelectedIndex < m_uEntryCount - 1 ? m_uOldSelectedIndex : m_uEntryCount - 1;

    if (m_uCurrentState != ASURA_GUIMENU_WIDGET_STATE_DISABLED) {
        UpdateEntryObjectBounds();

        if (m_fMoveDir > 0.0f) {
            m_bDirtyRect = true;
            m_fDisplayTargetOffsetY += 7.0f * fElapsedTime;
            if (m_fDisplayTargetOffsetY > m_fDisplayListOffsetY) {
                m_fDisplayTargetOffsetY = m_fDisplayListOffsetY;
                m_fMoveDir = 0.0f;
            }
        } else if (m_fMoveDir < 0.0f) {
            m_bDirtyRect = true;
            m_fDisplayTargetOffsetY -= 7.0f * fElapsedTime;
            if (m_fDisplayTargetOffsetY < m_fDisplayListOffsetY) {
                m_fDisplayTargetOffsetY = m_fDisplayListOffsetY;
                m_fMoveDir = 0.0f;
            }
        }
    }

    UpdateIcons();
    UpdateFlashingElements();
}

inline void Asura_GUIMenu_Widget_TextListBox::SetMaxAllowedEntries(unsigned int uMaxAllowedEntries)
{
    AllocateEntryList(uMaxAllowedEntries, m_uMaxAllowedEntries);
    m_uMaxAllowedEntries = uMaxAllowedEntries;
    m_bDirtyRect = true;
}

inline void Asura_GUIMenu_Widget_TextListBox::SetMaxDisplayedEntries(unsigned int uMaxDisplayedEntries)
{
    m_uMaxDisplayedEntries = uMaxDisplayedEntries;
    m_fEntryGapY = GetDims().height / (float)uMaxDisplayedEntries;
}

inline void Asura_GUIMenu_Widget_TextListBox::SetFontByName(const char *szFontName)
{
    m_xFontName = szFontName;
}

inline void Asura_GUIMenu_Widget_TextListBox::SetFontByName(const Asura_String &xFontName)
{
    SetFontByName(xFontName.Buffer);
}

inline void Asura_GUIMenu_Widget_TextListBox::SetFlashColour(unsigned int uColour)
{
    m_xFlashColour.m_fA = (int)(uColour & 0xff) / 255.0f;
    m_xFlashColour.m_fB = (int)((uColour >> 8) & 0xff) / 255.0f;
    m_xFlashColour.m_fG = (int)((uColour >> 16) & 0xff) / 255.0f;
    m_xFlashColour.m_fR = (int)(uColour >> 24) / 255.0f;
}

void Asura_GUIMenu_Widget_TextListBox::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Widget_Base::Copy(pxSource);

    const Asura_GUIMenu_Widget_TextListBox *pxSourceTextListBox = (const Asura_GUIMenu_Widget_TextListBox *)pxSource;

    Asura_GUIMenu_Dims xDims = pxSourceTextListBox->GetDims();
    m_xDims.width = xDims.width;
    m_xDims.height = xDims.height;
    SetMaxDisplayedEntries(pxSourceTextListBox->m_uMaxDisplayedEntries);
    SetMaxAllowedEntries(pxSourceTextListBox->m_uMaxAllowedEntries);
    SetFontByName(pxSourceTextListBox->GetFontName());
    m_uTextRenderFlags = pxSourceTextListBox->m_uTextRenderFlags;
    m_xCommandManager.Copy(&pxSourceTextListBox->m_xCommandManager);
    SetFlashColour(ColourToUInt(pxSourceTextListBox->m_xFlashColour));
    m_fFlashTimerStartVal = pxSourceTextListBox->m_fFlashTimerStartVal;
}

inline void Asura_GUIMenu_Widget_TextListBox::CheckAndClipObjectBounds(const Asura_Bounding_Rectangle &xOwnerRect,
                                                                       Asura_Bounding_Rectangle &xRect)
{
    if (xRect.MinY > xOwnerRect.MaxY || xRect.MaxY < xOwnerRect.MinY || xRect.MinX > xOwnerRect.MaxX ||
        xRect.MaxX < xOwnerRect.MinX) {
        xRect.MinX = xRect.MaxX = xRect.MinY = xRect.MaxY = 0.0f;
    } else {
        if (xRect.MaxY > xOwnerRect.MaxY)
            xRect.MaxY = xOwnerRect.MaxY;
        if (xRect.MinY < xOwnerRect.MinY)
            xRect.MinY = xOwnerRect.MinY;
        if (xRect.MaxX > xOwnerRect.MaxX)
            xRect.MaxX = xOwnerRect.MaxX;
        if (xRect.MinX < xOwnerRect.MinX)
            xRect.MinX = xOwnerRect.MinX;
    }
}

void Asura_GUIMenu_Widget_TextListBox::UpdateEntryObjectBounds()
{
    unsigned int i;
    float fWorldX, fWorldY;
    float fOffsetY;
    Asura_Bounding_Rectangle xOwnerRect;
    Asura_GUIMenu_Dims xBoundingDims;
    Asura_GUIMenu_Dims xDims;                    // declared after xBoundingDims

    if (m_bDirtyRect == true) {
        xDims = GetDims();
        GetWorldPos(&fWorldX, &fWorldY, 0);

        xOwnerRect.MinX = fWorldX;
        xOwnerRect.MinY = fWorldY;
        xOwnerRect.MaxX = fWorldX + xDims.width;
        xOwnerRect.MaxY = fWorldY + xDims.height;

        fOffsetY = -m_fDisplayTargetOffsetY * m_fEntryGapY;

        for (i = 0; i < m_uEntryCount; i++) {
            xBoundingDims = m_pxEntries[i].GetDims();

            m_pxBoundingRects[i].MinX = fWorldX;
            m_pxBoundingRects[i].MinY = fWorldY + fOffsetY;
            m_pxBoundingRects[i].MaxX = xBoundingDims.width + m_pxBoundingRects[i].MinX;
            m_pxBoundingRects[i].MaxY = xBoundingDims.height + m_pxBoundingRects[i].MinY;

            if (m_pxEntries[i].GetType() == ASURA_GUIMENU_TYPEID_ELEMENT_TEXT) {
                Asura_GUIMenu_Element_Text *pxTextElement = &m_pxEntries[i];
                pxTextElement->SetTextRenderFlag(32, false);
                pxTextElement->SetTextRenderFlag(64, false);
                if (m_pxBoundingRects[i].MinY < xOwnerRect.MinY)
                    pxTextElement->m_fOffsetY = m_pxBoundingRects[i].MinY - xOwnerRect.MinY;
                else
                    pxTextElement->m_fOffsetY = 0.0f;
            }

            CheckAndClipObjectBounds(xOwnerRect, m_pxBoundingRects[i]);

            fOffsetY += xBoundingDims.height;
        }

        m_bDirtyRect = false;
    }
}

bool Asura_GUIMenu_Widget_TextListBox::HandleInputAutoRepeat(bool bButtonDown)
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

inline void Asura_GUIMenu_Widget_TextListBox::StartDecrementFlash()
{
    m_fDecFlashTimerCountdown = m_fFlashTimerStartVal;
}

inline void Asura_GUIMenu_Widget_TextListBox::StartIncrementFlash()
{
    m_fIncFlashTimerCountdown = m_fFlashTimerStartVal;
}

unsigned int Asura_GUIMenu_Widget_TextListBox::ProcessInputActivity(const Asura_GUIMenu_Input &xInput)
{
    unsigned int uButtonsTrapped = 0;
    unsigned int uButtonPresses = xInput.m_uButtonPresses;
    unsigned int uMaxAllowedEntries = m_uMaxAllowedEntries;
    unsigned int uMaxDisplayedEntries = m_uMaxDisplayedEntries;
    bool bUpPressed = (uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_UP_HELD)) != 0;
    bool bDownPressed = (uButtonPresses & (1 << ASURA_GUIMENU_ACTION_BITSHIFT_DOWN_HELD)) != 0;

    if (bUpPressed)
        uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_UP_HELD);
    if (bDownPressed)
        uButtonsTrapped |= (1 << ASURA_GUIMENU_ACTION_BITSHIFT_DOWN_HELD);

    if (!HandleInputAutoRepeat(bUpPressed | bDownPressed)) {
        bUpPressed = false;
        bDownPressed = false;
    }

    if (bUpPressed) {
        if (m_uSelectedIndex) {
            m_uSelectedIndex--;
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_NAVIGATE);
            StartDecrementFlash();
            if (GetFlag(0x80) == true)
                Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                                       ASURA_GUIMENU_TYPEID_WIDGET_TEXTLISTBOX, m_uSelectedIndex);
            if (m_uSelectedIndex < (unsigned int)RoundToInt(m_fDisplayListOffsetY)) {
                m_bDirtyRect = true;
                m_fDisplayListOffsetY -= 1.0f;
                m_fMoveDir = -1.0f;
                if (m_fDisplayListOffsetY < 0.0f) {
                    m_fDisplayListOffsetY = 0.0f;
                    m_fMoveDir = 0.0f;
                }
            }
        } else {
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
        }
    } else if (bDownPressed) {
        if (m_uSelectedIndex < m_uEntryCount - 1) {
            m_uSelectedIndex++;
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_NAVIGATE);
            StartIncrementFlash();
            if (GetFlag(0x80) == true)
                Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                                       ASURA_GUIMENU_TYPEID_WIDGET_TEXTLISTBOX, m_uSelectedIndex);
            if (m_uSelectedIndex >= RoundToInt(m_fDisplayListOffsetY) + m_uMaxDisplayedEntries) {
                m_bDirtyRect = true;
                m_fDisplayListOffsetY += 1.0f;
                m_fMoveDir = 1.0f;
                if (m_fDisplayListOffsetY > (float)(uMaxAllowedEntries - uMaxDisplayedEntries)) {
                    m_fDisplayTargetOffsetY = (float)(uMaxAllowedEntries - uMaxDisplayedEntries);
                    m_fMoveDir = 0.0f;
                }
            }
        } else {
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
        }
    } else {
        uButtonsTrapped |= Asura_GUIMenu_Widget_Base::ProcessInputActivity(xInput);
    }

    return uButtonsTrapped;
}

bool Asura_GUIMenu_Widget_TextListBox::OnInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    Asura_GUIMenu_Widget_Base::OnInit(pxMessage);
    Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_REQUEST,
                                           ASURA_GUIMENU_TYPEID_WIDGET_TEXTLISTBOX, 0);
    return true;
}

bool Asura_GUIMenu_Widget_TextListBox::OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (GetFlag(0x40) == true)
        Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                               ASURA_GUIMENU_TYPEID_WIDGET_TEXTLISTBOX, m_uSelectedIndex);
    return true;
}

inline void Asura_GUIMenu_Widget_TextListBox::AddTextElement(const wchar_t *pwszTextString)
{
    if (m_uEntryCount < m_uMaxAllowedEntries) {
        m_pxEntries[m_uEntryCount++].SetText(pwszTextString);
        if (m_uSelectedIndex == 0xffffffff)
            m_uSelectedIndex = 0;
        m_bDirtyRect = true;
    }
}

bool Asura_GUIMenu_Widget_TextListBox::OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (pxMessage->uFromID != m_uHashID && pxMessage->WidgetType == ASURA_GUIMENU_TYPEID_WIDGET_TEXTLISTBOX) {
        switch (pxMessage->uActionType >> 16) {
        case 1:
            ClearAllEntries();
            break;
        case 2:
            Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                                   ASURA_GUIMENU_TYPEID_WIDGET_TEXTLISTBOX, m_uSelectedIndex);
            break;
        case 3:
            if (pxMessage->uData < m_uEntryCount) {
                m_uSelectedIndex = pxMessage->uData;
                FocusOnSelected();
            }
            break;
        case 4:
            AddTextElement((const wchar_t *)pxMessage->uData);
            break;
        }
    }
    return true;
}

void Asura_GUIMenu_Widget_TextListBox::FocusOnSelected()
{
    unsigned int uMaxDisplayedEntries = m_uMaxDisplayedEntries;
    m_bDirtyRect = true;
    m_fDisplayListOffsetY = (float)m_uSelectedIndex;
    if (m_uSelectedIndex > m_uEntryCount - uMaxDisplayedEntries)
        m_fDisplayListOffsetY = (float)(m_uEntryCount - uMaxDisplayedEntries);
    if (m_uSelectedIndex < uMaxDisplayedEntries)
        m_fDisplayListOffsetY = 0.0f;
    m_fDisplayTargetOffsetY = m_fDisplayListOffsetY;
}

bool Asura_GUIMenu_Widget_TextListBox::OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (pxMessage->uFromID != m_uHashID)
        Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                               ASURA_GUIMENU_TYPEID_WIDGET_TEXTLISTBOX, m_uSelectedIndex);
    return true;
}

bool Asura_GUIMenu_Widget_TextListBox::OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (GetFlag(0x80) == true && pxMessage->uData == (1 << ASURA_GUIMENU_ACTION_BITSHIFT_ACCEPT)) {
        Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                               ASURA_GUIMENU_TYPEID_WIDGET_TEXTLISTBOX, m_uSelectedIndex);
        Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_NAVIGATE);
    }
    m_xCommandManager.Execute(pxMessage->uData, m_uSelectedIndex, true);
    return true;
}

bool Asura_GUIMenu_Widget_TextListBox::OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_fFadeAmount = 1.0f;
    m_bFadeUp = false;
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_ON;
    return true;
}

bool Asura_GUIMenu_Widget_TextListBox::OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_fFadeAmount = 1.0f;
    m_bFadeUp = false;
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF;
    return true;
}

bool Asura_GUIMenu_Widget_TextListBox::OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage)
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

Asura_String Asura_GUIMenu_Widget_TextListBox::GetFontName() const
{
    return Asura_String(m_xFontName.Buffer);
}

void Asura_GUIMenu_Widget_TextListBox::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject,
                                                           unsigned int uChunkVersion)
{
    float fWidth, fHeight;
    unsigned int uMaxAllowed, uMaxDisplayed;
    char acName[256];

    Asura_GUIMenu_Widget_Base::ReadFromChunkStream(xStream, pxParentObject, 0xffffffff);

    ReadAllChildObjects(xStream, this);

    xStream >> fWidth;
    xStream >> fHeight;
    xStream >> uMaxAllowed;
    xStream >> uMaxDisplayed;
    xStream.ReadString(acName, sizeof(acName));
    SetFontByName(acName);

    if (uChunkVersion >= 1)
        xStream >> m_uTextRenderFlags;
    if (uChunkVersion >= 2)
        m_xCommandManager.ReadFromChunkStream(xStream);
    if (uChunkVersion >= 3)
        m_xPopulationFunction.ReadFromChunkStream(xStream);
    if (uChunkVersion >= 4) {
        unsigned int uHashDecID, uHashIncID;
        xStream >> uHashDecID;
        xStream >> uHashIncID;
        Asura_GUIMenu_Root *pxTempRoot = FindContainerItemByID(uHashDecID);
        m_pxDecImage = (Asura_GUIMenu_Element_Image *)pxTempRoot;
        pxTempRoot = FindContainerItemByID(uHashIncID);
        m_pxIncImage = (Asura_GUIMenu_Element_Image *)pxTempRoot;
        xStream >> m_xFlashColour.m_fR;
        xStream >> m_xFlashColour.m_fG;
        xStream >> m_xFlashColour.m_fB;
        xStream >> m_xFlashColour.m_fA;
        xStream >> m_fFlashTimerStartVal;
    }
    if (uChunkVersion >= 5) {
        xStream >> m_fInitialRepeatDelay;
        xStream >> m_fSecondaryRepeatDelay;
    }
    if (uChunkVersion >= 6)
        xStream >> m_fTextScrollRate;

    SetDims(fWidth, fHeight);
    SetMaxDisplayedEntries(uMaxDisplayed);
    SetMaxAllowedEntries(uMaxAllowed);
}

void Asura_GUIMenu_Widget_TextListBox::AddTextElementCallback(const wchar_t *pwszTextString)
{
    s_pxThis->AddTextElement(pwszTextString);
}

void Asura_GUIMenu_Widget_TextListBox::SetupDefaultElements()
{
}

void Asura_GUIMenu_Widget_TextListBox::AllocateEntryList(unsigned int uNewListSize,  unsigned int uOldListSize)
{
    Asura_GUIMenu_Element_Text *pxList = Asura_GUIMenu_System::CreateTextElementArray(uNewListSize);
    Asura_Bounding_Rectangle *pxRects = new Asura_Bounding_Rectangle[uNewListSize];
    memset(pxRects, 0, uNewListSize * sizeof(Asura_Bounding_Rectangle));

    DeAllocateEntryList();

    Asura_GUIMenu_Dims xDims;
    xDims.width = GetDims().width;
    xDims.height = m_fEntryGapY;
    for (unsigned int u = 0; u < uNewListSize; u++) {
        pxList[u].SetFontByName(m_xFontName.Buffer);
        pxList[u].m_uTextRenderFlags = m_uTextRenderFlags;
        pxList[u].SetColour(GetColour());
        pxList[u].SetDims(xDims);
        pxList[u].m_fScrollRate = m_fTextScrollRate;
    }

    m_pxEntries = pxList;
    m_pxBoundingRects = pxRects;
}
