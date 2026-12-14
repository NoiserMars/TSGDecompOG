// Menu progress bar. Position between a min and a max value, shown by cropping up to four overlay images along their
// axes (and their texture coords when flagged). Its own messages set the position, query it or step it; the position
// goes back as a percentage.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Widget_ProgressBar.h"
#include "Asura_GUIMenu_Element_Image.h"
#include "Asura_GUIMenu_MessagePump.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Render.h"
#include "Asura_RGBA_Packing.h"
#include "Asura_Mem.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Group widget helpers: a hidden group draws nothing; a bar flagged for it is drawn without the widescreen offset,
// which is restored afterwards.
static inline void SetGroupOffsetForWidescreen(bool bOffset)
{
    if (Asura_Render::s_bOffsetForWidescreen != (unsigned int)bOffset)
        Asura_Render::Platform_FlushDisplay();
    Asura_Render::s_bOffsetForWidescreen = bOffset;
}

static inline bool GroupHidden(const Asura_GUIMenu_Root *pxRoot)
{
    return (pxRoot->m_uFlags & 0x100) != 0;
}

Asura_GUIMenu_Widget_ProgressBar::Asura_GUIMenu_Widget_ProgressBar()
    : m_fElapsedTime(0.0f), m_fPosition(0.0f), m_fOldPosition(0.0f), m_fMinValue(0.0f), m_fMaxValue(1.0f),
      m_fStepValue(0.0f)
{
    unsigned int u;

    m_uType = ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR;

    for (u = 0; u < 4; u++) {
        m_axImageOverlayToChange[u].uHashImageID = 0;
        Asura_Mem::Platform_Set(&m_axImageOverlayToChange[u].xOrgRect, 0, sizeof(Asura_Bounding_Rectangle));
        Asura_Mem::Platform_Set(&m_axImageOverlayToChange[u].xCurrentRect, 0, sizeof(Asura_Bounding_Rectangle));
        m_axImageOverlayToChange[u].xOrgUV0.u = m_axImageOverlayToChange[u].xOrgUV0.v = 0.0f;
        m_axImageOverlayToChange[u].xOrgUV1.u = m_axImageOverlayToChange[u].xOrgUV1.v = 0.0f;
        m_axImageOverlayToChange[u].xCurrentUV0.u = m_axImageOverlayToChange[u].xCurrentUV0.v = 0.0f;
        m_axImageOverlayToChange[u].xCurrentUV1.u = m_axImageOverlayToChange[u].xCurrentUV1.v = 0.0f;
        m_axImageOverlayToChange[u].eAxisMovement = ASURA_GUIMENU_PROGRESSBAR_AXIS_NONE;
        m_axImageOverlayToChange[u].uOverlayFlags = 0;
    }
}

Asura_GUIMenu_Widget_ProgressBar::~Asura_GUIMenu_Widget_ProgressBar()
{
}

// The position mapped into the bar's value range.
inline float Asura_GUIMenu_Widget_ProgressBar::GetBarPos() const
{
    float fMin = m_fMinValue;
    float fRange = m_fMaxValue - fMin;
    return fMin + fRange * m_fPosition;
}

// The overlay slot showing the image with this hash, or -1.
inline int Asura_GUIMenu_Widget_ProgressBar::IsImageOverlay(unsigned int uHashID)
{
    int iIndex = -1;
    for (int i = 0; i < 4; i++) {
        if (uHashID == m_axImageOverlayToChange[i].uHashImageID) {
            iIndex = i;
            break;
        }
    }
    return iIndex;
}

void Asura_GUIMenu_Widget_ProgressBar::Render(unsigned int uState)
{
    unsigned int u;
    Asura_GUIMenu_Widget_State eState;

    if (!GroupHidden(this)) {
        bool bOffsetForWidescreen = Asura_Render::s_bOffsetForWidescreen;
        if ((m_uFlags & 0x4000) && bOffsetForWidescreen)
            SetGroupOffsetForWidescreen(false);
        float fConditionVal = GetBarPos();
        eState = m_uCurrentState;
        for (u = 0; u < m_uContainerPartsCount; u++) {
            if (m_ppxContainerParts[u]->IsActionEnabled(eState)) {
                if (m_ppxContainerParts[u]->IsDisplayConditionMet((int)fConditionVal) == true) {
                    int iOverlayIndex = IsImageOverlay(m_ppxContainerParts[u]->m_uHashID);
                    if (iOverlayIndex != -1)
                        RenderImageOverlay(iOverlayIndex);
                    else
                        m_ppxContainerParts[u]->Render(uState);
                }
            }
        }
        SetGroupOffsetForWidescreen(bOffsetForWidescreen);
    }
}

// A copy of the overlay slot, or a cleared record for an index out of range.
inline Asura_GUIMenu_ProgressBar_Overlay_Info
Asura_GUIMenu_Widget_ProgressBar::GetActiveOverlayImageData(unsigned int uIndex) const
{
    Asura_GUIMenu_ProgressBar_Overlay_Info xInfo;
    Asura_Mem::Platform_Set(&xInfo, 0, sizeof(Asura_GUIMenu_ProgressBar_Overlay_Info));
    if (uIndex < 4)
        xInfo = m_axImageOverlayToChange[uIndex];
    return xInfo;
}

// The overlay slot, or null for an index out of range.
inline Asura_GUIMenu_ProgressBar_Overlay_Info *Asura_GUIMenu_Widget_ProgressBar::GetActiveOverlayImageDataPtr(unsigned int uIndex)
{
    Asura_GUIMenu_ProgressBar_Overlay_Info *pxInfo = 0;
    if (uIndex < 4)
        pxInfo = &m_axImageOverlayToChange[uIndex];
    return pxInfo;
}

void Asura_GUIMenu_Widget_ProgressBar::RenderImageOverlay(int iOverlayIndex)
{
    unsigned int uOverlayIndex = iOverlayIndex;
    Asura_Overlay_Quad xQuad;
    Asura_GUIMenu_Element_Image *pxImage;
    float fX, fY;

    if (iOverlayIndex >= 0 && iOverlayIndex < 4) {
        pxImage = (Asura_GUIMenu_Element_Image *)FindContainerItemByID(GetActiveOverlayImageData(uOverlayIndex).uHashImageID);
        if (pxImage) {
            fX = fY = 0.0f;
            Asura_GUIMenu_ProgressBar_Overlay_Info *pxOverlay = GetActiveOverlayImageDataPtr(uOverlayIndex);
            Asura_GUIMenu_Root *pxParent = pxImage->m_pxParent;
            if (pxParent)
                pxParent->GetWorldPos(&fX, &fY, 0);

            Asura_RGBA col = pxImage->GetColour();
            xQuad.Colour = PackColour(col);
            xQuad.m_bNonRotated = true;
            xQuad.m_bGouraudShaded = false;
            xQuad.TextureIndex = pxImage->GetTexture();
            xQuad.TranslucencyMode = pxImage->GetTranslucencyMode();
            xQuad.SetRectXY(fX + pxOverlay->xCurrentRect.MinX - 0.5f, fY + pxOverlay->xCurrentRect.MinY - 0.5f,
                            pxOverlay->xCurrentRect.MaxX, pxOverlay->xCurrentRect.MaxY);

            xQuad.U[0] = pxOverlay->xCurrentUV0.u;
            xQuad.V[0] = pxOverlay->xCurrentUV0.v;

            xQuad.U[1] = pxOverlay->xCurrentUV1.u;
            xQuad.V[1] = pxOverlay->xCurrentUV0.v;

            xQuad.U[2] = pxOverlay->xCurrentUV1.u;
            xQuad.V[2] = pxOverlay->xCurrentUV1.v;

            xQuad.U[3] = pxOverlay->xCurrentUV0.u;
            xQuad.V[3] = pxOverlay->xCurrentUV1.v;

            xQuad.Render(true);
        }
    }
}

void Asura_GUIMenu_Widget_ProgressBar::Update(float fElapsedTime)
{
    unsigned int u;

    Asura_GUIMenu_Root::Update(fElapsedTime);
    m_fElapsedTime = fElapsedTime;
    UpdateProgressBarElementInfo();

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
}

// Sets both bounds, the smaller as the minimum.
inline void Asura_GUIMenu_Widget_ProgressBar::SetMinAndMaxValue(float fMin, float fMax)
{
    m_fMinValue = fMin < fMax ? fMin : fMax;
    m_fMaxValue = fMin > fMax ? fMin : fMax;
}

// A step larger than the range is ignored.
inline void Asura_GUIMenu_Widget_ProgressBar::SetStepValue(float fStep)
{
    float fRange = GetMaximumValue() - GetMinimumValue();
    if (fStep <= fRange)
        m_fStepValue = fStep;
}

void Asura_GUIMenu_Widget_ProgressBar::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Widget_Base::Copy(pxSource);
    const Asura_GUIMenu_Widget_ProgressBar *pxSourceProgressBar = (const Asura_GUIMenu_Widget_ProgressBar *)pxSource;
    SetMinAndMaxValue(pxSourceProgressBar->m_fMinValue, pxSourceProgressBar->m_fMaxValue);
    SetStepValue(pxSourceProgressBar->m_fStepValue);
    CopyOverlayInfo(pxSourceProgressBar);
}

// The container item with this hash, or null.
inline Asura_GUIMenu_Root *Asura_GUIMenu_Widget_ProgressBar::SearchForOverlayContainerItem(unsigned int uHashID) const
{
    unsigned int u;
    Asura_GUIMenu_Root *pxFound = 0;
    for (u = 0; u < GetContainerCount(); u++) {
        Asura_GUIMenu_Root *pxItem = GetContainerItem(u);
        if (uHashID == pxItem->m_uHashID) {
            pxFound = pxItem;
            break;
        }
    }
    return pxFound;
}

// NOTE: kept out of line (no automatic inlining), so Copy calls it.
#pragma auto_inline off
void Asura_GUIMenu_Widget_ProgressBar::CopyOverlayInfo(const Asura_GUIMenu_Widget_ProgressBar *pxSourceProgressBar)
{
    unsigned int u;
    Asura_GUIMenu_Root *pxDestItem;
    Asura_String xLocalName;

    for (u = 0; u < 4; u++) {
        const Asura_GUIMenu_ProgressBar_Overlay_Info *pxSourceOverlay = &pxSourceProgressBar->m_axImageOverlayToChange[u];
        if (pxSourceOverlay) {
            Asura_GUIMenu_Root *pxSourceItem =
                pxSourceProgressBar->SearchForOverlayContainerItem(pxSourceOverlay->uHashImageID);
            if (pxSourceItem) {
                xLocalName = pxSourceItem->m_xName.Buffer;
                pxDestItem = FindContainerItemByLocalName(xLocalName);
                if (pxDestItem)
                    SetActiveOverlayImageData(u, pxDestItem->m_uHashID, pxSourceOverlay->eAxisMovement,
                                              pxSourceOverlay->uOverlayFlags);
            }
        }
    }
}
#pragma auto_inline reset

void Asura_GUIMenu_Widget_ProgressBar::UpdateProgressBarElementInfo()
{
    unsigned int i;
    float fX0, fY0, fX1, fY1;
    float fU0, fV0, fU1, fV1;
    float fWidth, fHeight;

    for (i = 0; i < 4; i++) {
        Asura_GUIMenu_ProgressBar_Overlay_Info *pxOverlay = GetActiveOverlayImageDataPtr(i);

        if (m_axImageOverlayToChange[i].uHashImageID != 0) {
            pxOverlay->xCurrentRect = pxOverlay->xOrgRect;
            pxOverlay->xCurrentUV0 = pxOverlay->xOrgUV0;
            pxOverlay->xCurrentUV1 = pxOverlay->xOrgUV1;

            switch (pxOverlay->eAxisMovement) {
            case ASURA_GUIMENU_PROGRESSBAR_AXIS_NORTH:
                fY0 = pxOverlay->xOrgRect.MinY;
                fY1 = fY0 + pxOverlay->xOrgRect.MaxY;

                fHeight = fY1 - fY0;
                pxOverlay->xCurrentRect.MinY = fY1 - fHeight * m_fPosition;
                pxOverlay->xCurrentRect.MaxY = fHeight * m_fPosition;

                if (pxOverlay->uOverlayFlags & 1) {
                    fV0 = pxOverlay->xOrgUV0.v;
                    fV1 = pxOverlay->xOrgUV1.v;
                    fHeight = fV1 - fV0;

                    pxOverlay->xCurrentUV0.v = fV1 - fHeight * m_fPosition;
                }
                break;

            case ASURA_GUIMENU_PROGRESSBAR_AXIS_EAST:
                pxOverlay->xCurrentRect.MaxX = pxOverlay->xOrgRect.MaxX * m_fPosition;

                if (pxOverlay->uOverlayFlags & 1) {
                    fU0 = pxOverlay->xOrgUV0.u;
                    fU1 = pxOverlay->xOrgUV1.u;
                    fWidth = fU1 - fU0;

                    pxOverlay->xCurrentUV1.u = fU0 + fWidth * m_fPosition;
                }
                break;

            case ASURA_GUIMENU_PROGRESSBAR_AXIS_SOUTH:
                pxOverlay->xCurrentRect.MaxY = pxOverlay->xOrgRect.MaxY * m_fPosition;

                if (pxOverlay->uOverlayFlags & 1) {
                    // NOTE: the texture coordinates here are taken from the u components.
                    fV0 = pxOverlay->xOrgUV0.u;
                    fV1 = pxOverlay->xOrgUV1.u;
                    fHeight = fV1 - fV0;

                    pxOverlay->xCurrentUV1.v = fV0 + fHeight * m_fPosition;
                }
                break;

            case ASURA_GUIMENU_PROGRESSBAR_AXIS_WEST:
                fX0 = pxOverlay->xOrgRect.MinX;
                fX1 = fX0 + pxOverlay->xOrgRect.MaxX;

                fWidth = fX1 - fX0;
                pxOverlay->xCurrentRect.MinX = fX1 - fWidth * m_fPosition;
                pxOverlay->xCurrentRect.MaxX = fWidth * m_fPosition;

                if (pxOverlay->uOverlayFlags & 1) {
                    fU0 = pxOverlay->xOrgUV0.u;
                    fU1 = pxOverlay->xOrgUV1.u;
                    fWidth = fU1 - fU0;

                    pxOverlay->xCurrentUV0.u = fU1 - fWidth * m_fPosition;
                }
                break;
            }
        }
    }
}

bool Asura_GUIMenu_Widget_ProgressBar::OnInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    Asura_GUIMenu_Widget_Base::OnInit(pxMessage);
    Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_REQUEST,
                                           ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR, 0);
    return true;
}

bool Asura_GUIMenu_Widget_ProgressBar::OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    if (GetFlag(0x80) == true)
        Asura_GUIMenu_MessagePump::PostMessage(0xffffffff, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                               ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR, RoundToInt(100.0f * m_fPosition));
    return true;
}

// A value inside the range becomes the 0..1 position, clamped.
inline void Asura_GUIMenu_Widget_ProgressBar::UpdateBarPos(float fNewPos)
{
    float fMin = m_fMinValue;
    if (fNewPos >= fMin && fNewPos <= m_fMaxValue) {
        float fPos = fNewPos - fMin;
        fPos /= m_fMaxValue - fMin;
        m_fPosition = fPos;
        if (m_fPosition > 1.0f)
            m_fPosition = 1.0f;
        if (m_fPosition < 0.0f)
            m_fPosition = 0.0f;
    }
}

// One step up or down, kept only while the new position stays inside the range.
inline void Asura_GUIMenu_Widget_ProgressBar::AddStep()
{
    float fMin = GetMinimumValue();
    float fMax = GetMaximumValue();
    float fRange = fMax - fMin;
    float fNewPos = fMin + fRange * m_fPosition + GetStepValue();
    if (fNewPos >= fMin && fNewPos <= fMax) {
        m_fPosition = (fNewPos - fMin) / fRange;
        if (m_fPosition > 1.0f)
            m_fPosition = 1.0f;
        if (m_fPosition < 0.0f)
            m_fPosition = 0.0f;
    }
}

inline void Asura_GUIMenu_Widget_ProgressBar::SubstractStep()
{
    float fMin = GetMinimumValue();
    float fMax = GetMaximumValue();
    float fRange = fMax - fMin;
    float fNewPos = fMin + fRange * m_fPosition - GetStepValue();
    if (fNewPos >= fMin && fNewPos <= fMax) {
        m_fPosition = (fNewPos - fMin) / fRange;
        if (m_fPosition > 1.0f)
            m_fPosition = 1.0f;
        if (m_fPosition < 0.0f)
            m_fPosition = 0.0f;
    }
}

bool Asura_GUIMenu_Widget_ProgressBar::OnDataChange(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bHandled = false;
    float fFinalValue;

    if (pxMessage->uFromID != m_uHashID) {
        if (pxMessage->WidgetType == ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR) {
            switch (pxMessage->uActionType >> 16) {
            case ASURA_GUIMENU_PROGRESSBAR_SETPOSITION:
                UpdateBarPos((float)pxMessage->uData / 100.0f);
                break;
            case ASURA_GUIMENU_PROGRESSBAR_GETPOSITION:
                fFinalValue = GetBarPos();
                Asura_GUIMenu_MessagePump::PostMessage(pxMessage->uFromID, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                                       ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR,
                                                       RoundToInt(100.0f * fFinalValue));
                break;
            case ASURA_GUIMENU_PROGRESSBAR_ADD_STEP:
                AddStep();
                break;
            case ASURA_GUIMENU_PROGRESSBAR_SUBTRACT_STEP:
                SubstractStep();
                break;
            }
        }
        bHandled = true;
    }
    return bHandled;
}

bool Asura_GUIMenu_Widget_ProgressBar::OnDataRequest(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    bool bHandled = false;
    float fMin, fMax;
    float fRange, fFinalValue;

    if (pxMessage->uFromID != m_uHashID) {
        fMin = m_fMinValue;
        fMax = m_fMaxValue;

        fRange = fMax - fMin;
        fFinalValue = fMin + fRange * m_fPosition;

        Asura_GUIMenu_MessagePump::PostMessage(pxMessage->uFromID, m_uHashID, ASURA_GUIMENU_UI_MSG_ON_DATA_CHANGE,
                                               ASURA_GUIMENU_TYPEID_WIDGET_PROGRESSBAR, RoundToInt(100.0f * fFinalValue));
        bHandled = true;
    }
    return bHandled;
}

bool Asura_GUIMenu_Widget_ProgressBar::OnClicked(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    return true;
}

bool Asura_GUIMenu_Widget_ProgressBar::OnRollIn(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_ON;
    return true;
}

bool Asura_GUIMenu_Widget_ProgressBar::OnRollOut(const Asura_Message_GUIMenu_Notify *pxMessage)
{
    m_uCurrentState = ASURA_GUIMENU_WIDGET_STATE_ROLL_OFF;
    return true;
}

bool Asura_GUIMenu_Widget_ProgressBar::OnEnable(const Asura_Message_GUIMenu_Notify *pxMessage)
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

void Asura_GUIMenu_Widget_ProgressBar::SetActiveOverlayImageData(unsigned int uIndex, unsigned int uHashImageID,
                                                                 Asura_GUIMenu_ProgressBar_Axis_Movement eAxisMovement,
                                                                 unsigned int uOverlayFlags)
{
    Asura_GUIMenu_Root *pxItem;
    Asura_GUIMenu_Element_Image *pxImageItem;

    if (uIndex < 4) {
        pxItem = FindContainerItemByID(uHashImageID);
        if (pxItem) {
            if (pxItem->GetType() != ASURA_GUIMENU_TYPEID_ELEMENT_IMAGE)
                return;
            pxImageItem = (Asura_GUIMenu_Element_Image *)pxItem;

            m_axImageOverlayToChange[uIndex].uHashImageID = pxImageItem->m_uHashID;
            m_axImageOverlayToChange[uIndex].eAxisMovement = eAxisMovement;
            m_axImageOverlayToChange[uIndex].uOverlayFlags = uOverlayFlags;

            Asura_Vector_3 xImagePos;
            xImagePos = pxImageItem->GetLocalPos();
            m_axImageOverlayToChange[uIndex].xOrgRect.MinX = xImagePos.x;
            m_axImageOverlayToChange[uIndex].xOrgRect.MinY = xImagePos.y;

            Asura_GUIMenu_Dims xDims;
            xDims = pxImageItem->GetDims();
            m_axImageOverlayToChange[uIndex].xOrgRect.MaxX = xDims.width;
            m_axImageOverlayToChange[uIndex].xOrgRect.MaxY = xDims.height;

            m_axImageOverlayToChange[uIndex].xOrgUV0 = pxImageItem->GetUV(0);
            m_axImageOverlayToChange[uIndex].xOrgUV1 = pxImageItem->GetUV(1);
        } else {
            m_axImageOverlayToChange[uIndex].uHashImageID = 0;
            Asura_Mem::Platform_Set(&m_axImageOverlayToChange[uIndex].xOrgRect, 0, sizeof(Asura_Bounding_Rectangle));
            Asura_Mem::Platform_Set(&m_axImageOverlayToChange[uIndex].xCurrentRect, 0, sizeof(Asura_Bounding_Rectangle));
            m_axImageOverlayToChange[uIndex].xOrgUV0.u = m_axImageOverlayToChange[uIndex].xOrgUV0.v = 0.0f;
            m_axImageOverlayToChange[uIndex].xOrgUV1.u = m_axImageOverlayToChange[uIndex].xOrgUV1.v = 0.0f;
            m_axImageOverlayToChange[uIndex].xCurrentUV0.u = m_axImageOverlayToChange[uIndex].xCurrentUV0.v = 0.0f;
            m_axImageOverlayToChange[uIndex].xCurrentUV1.u = m_axImageOverlayToChange[uIndex].xCurrentUV1.v = 0.0f;
            m_axImageOverlayToChange[uIndex].eAxisMovement = ASURA_GUIMENU_PROGRESSBAR_AXIS_NONE;
            m_axImageOverlayToChange[uIndex].uOverlayFlags = 0;
        }
    }
}

void Asura_GUIMenu_Widget_ProgressBar::SetupDefaultElements()
{
}

// A new maximum below the minimum (or minimum above the maximum) is ignored.
inline void Asura_GUIMenu_Widget_ProgressBar::SetMaximumValue(float fMax)
{
    float fMin = m_fMinValue;
    if (fMax > fMin)
        m_fMaxValue = fMax;
}

inline void Asura_GUIMenu_Widget_ProgressBar::SetMinimumValue(float fMin)
{
    float fMax = m_fMaxValue;
    if (fMin < fMax)
        m_fMinValue = fMin;
}

void Asura_GUIMenu_Widget_ProgressBar::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject,
                                                           unsigned int uChunkVersion)
{
    unsigned int u, uHashImageID, uAxisMovement, uOverlayFlags;

    Asura_GUIMenu_Widget_Base::ReadFromChunkStream(xStream, pxParentObject, 0xffffffff);
    ReadAllChildObjects(xStream, this);

    float fTemp;
    xStream >> fTemp;
    SetMaximumValue(fTemp);
    xStream >> fTemp;
    SetMinimumValue(fTemp);
    xStream >> fTemp;
    SetStepValue(fTemp);

    for (u = 0; u < 4; u++) {
        xStream >> uHashImageID;
        xStream >> uAxisMovement;
        xStream >> uOverlayFlags;
        SetActiveOverlayImageData(u, uHashImageID, (Asura_GUIMenu_ProgressBar_Axis_Movement)uAxisMovement, uOverlayFlags);
    }
}
