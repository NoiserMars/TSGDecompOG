// GUI status-text element: one localised string chosen by a console variable. Update picks the first text entry whose
// display condition holds for the variable's value; Render prints it through the font system inside the element's rect.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Element_StatusText.h"
#include "Asura_RGBA_Packing.h"
#include "Asura_Bounding_Rectangle.h"
#include "Asura_Font_System.h"
#include "Asura_HashedLocalisedText.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Mem.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline bool Asura_GUIMenu_Element_StatusText::IsStatusConditionMet(Asura_GUIMenu_Display_Condition eCondition, int iThreshold,
                                                                   int iValue)
{
    switch (eCondition) {
    case ASURA_GUIMENU_CONDITION_EQUAL:
        return iValue == iThreshold;
    case ASURA_GUIMENU_CONDITION_GREATER:
        return iValue > iThreshold;
    case ASURA_GUIMENU_CONDITION_GREATER_EQUAL:
        return iValue >= iThreshold;
    case ASURA_GUIMENU_CONDITION_LESS:
        return iValue < iThreshold;
    case ASURA_GUIMENU_CONDITION_LESS_EQUAL:
        return iValue <= iThreshold;
    default:
        return true;
    }
}

inline void Asura_GUIMenu_Element_StatusText::SetFontByName(const Asura_String &xFontName)
{
    m_xFontName = xFontName.Buffer;
    m_iFontID = -1;
}

inline void Asura_GUIMenu_Element_StatusText::SetFontScale(float fFontScale)
{
    m_fFontScale = fFontScale;
}

inline float Asura_GUIMenu_Element_StatusText::GetFontScale() const
{
    return m_fFontScale;
}

inline unsigned int Asura_GUIMenu_Element_StatusText::GetTextRenderFlags() const
{
    return m_uTextRenderFlags;
}

inline void Asura_GUIMenu_Element_StatusText::SetTextRenderFlags(unsigned int uFlags)
{
    m_uTextRenderFlags = uFlags;
}

inline unsigned int Asura_GUIMenu_Element_StatusText::GetTextEntryCount() const
{
    return m_uTextInfoEntryCount;
}

inline Asura_GUIMenu_StatusText_Info *Asura_GUIMenu_Element_StatusText::GetTextEntry(unsigned int uIndex) const
{
    Asura_GUIMenu_StatusText_Info *pxEntry = 0;
    if (uIndex < m_uTextInfoEntryCount) {
        pxEntry = &m_pxTextInfoEntries[uIndex];
    }
    return pxEntry;
}

inline void Asura_GUIMenu_Element_StatusText::AllocateStatusTextArraySpace(unsigned int uMaxStatusTextCount)
{
    if (uMaxStatusTextCount && !m_pxTextInfoEntries) {
        m_uMaxTextInfoEntryCount = uMaxStatusTextCount;
        m_pxTextInfoEntries = new Asura_GUIMenu_StatusText_Info[uMaxStatusTextCount];
        m_uTextInfoEntryCount = 0;
        for (unsigned int u = 0; u < m_uMaxTextInfoEntryCount; ++u) {
            Asura_Mem::Platform_Set(&m_pxTextInfoEntries[u], 0, sizeof(Asura_GUIMenu_StatusText_Info));
        }
    }
}

inline void Asura_GUIMenu_Element_StatusText::ExpandStatusTextArraySpace()
{
    if (m_uTextInfoEntryCount == m_uMaxTextInfoEntryCount) {
        unsigned int uNewMax = m_uMaxTextInfoEntryCount + 5;
        Asura_GUIMenu_StatusText_Info *pxNewEntries = new Asura_GUIMenu_StatusText_Info[uNewMax];
        if (pxNewEntries) {
            for (unsigned int u = 0; u < uNewMax; ++u) {
                Asura_Mem::Platform_Set(&pxNewEntries[u], 0, sizeof(Asura_GUIMenu_StatusText_Info));
            }
            if (m_pxTextInfoEntries) {
                Asura_Mem::Platform_Copy(pxNewEntries, m_pxTextInfoEntries,
                                         m_uMaxTextInfoEntryCount * sizeof(Asura_GUIMenu_StatusText_Info));
                delete[] m_pxTextInfoEntries;
            }
            m_uMaxTextInfoEntryCount = uNewMax;
            m_pxTextInfoEntries = pxNewEntries;
        }
    }
}

inline void Asura_GUIMenu_Element_StatusText::AddTextInfo(unsigned int uTextPage, unsigned int uTextID,
                                                          Asura_GUIMenu_Display_Condition eCondition, int iDisplayThreshold,
                                                          Asura_RGBA &xColour)
{
    if (m_uTextInfoEntryCount == m_uMaxTextInfoEntryCount) {
        ExpandStatusTextArraySpace();
    }
    m_pxTextInfoEntries[m_uTextInfoEntryCount].m_uTextPage = uTextPage;
    m_pxTextInfoEntries[m_uTextInfoEntryCount].m_uTextID = uTextID;
    m_pxTextInfoEntries[m_uTextInfoEntryCount].m_xDisplayParams.m_eConditionCompare = eCondition;
    m_pxTextInfoEntries[m_uTextInfoEntryCount].m_xDisplayParams.m_iDisplayConditionThreshold = iDisplayThreshold;
    m_pxTextInfoEntries[m_uTextInfoEntryCount].m_xColour = xColour;
    m_uTextInfoEntryCount++;
}

Asura_GUIMenu_Element_StatusText::Asura_GUIMenu_Element_StatusText()
    : m_iCurrentConsoleVarValue(0), m_iFontID(-1), m_fOffsetX(0.0f), m_fOffsetY(0.0f), m_fFontScale(1.0f),
      m_uTextRenderFlags(0), m_uTextInfoEntryCount(0), m_uMaxTextInfoEntryCount(0), m_pxTextInfoEntries(0),
      m_uActiveTextPage(0), m_uActiveTextHash(0)
{
    unsigned int uColour = 0;
    m_xActiveTextColour.m_fB = (int)(uColour & 0xff) / 255.0f;
    m_xActiveTextColour.m_fG = (int)((uColour >> 8) & 0xff) / 255.0f;
    m_xActiveTextColour.m_fR = (int)((uColour >> 16) & 0xff) / 255.0f;
    m_xActiveTextColour.m_fA = (int)((uColour >> 24) & 0xff) / 255.0f;
    m_uType = ASURA_GUIMENU_TYPEID_ELEMENT_STATUSTEXT;
}

Asura_GUIMenu_Element_StatusText::~Asura_GUIMenu_Element_StatusText()
{
    if (m_pxTextInfoEntries) {
        delete[] m_pxTextInfoEntries;
        m_pxTextInfoEntries = 0;
        m_uTextInfoEntryCount = 0;
        m_uMaxTextInfoEntryCount = 0;
    }
}

void Asura_GUIMenu_Element_StatusText::Render(unsigned int uState)
{
    Asura_GUIMenu_Element_Base::Render(uState);
}

void Asura_GUIMenu_Element_StatusText::Render(unsigned int uState, float fX0, float fY0, float fX1, float fY1)
{
    Asura_Bounding_Rectangle xRect;
    const wchar_t *pwszText = 0;
    float fFontScale = m_fFontScale;
    float fOffsetX = m_fOffsetX;
    float fOffsetY = m_fOffsetY;
    unsigned int uRenderFlags = m_uTextRenderFlags;
    int iFontID;

    if (m_iFontID == -1) {
        if (m_xFontName.Buffer) {
            m_iFontID = Asura_Font_System::GetFontHandle(m_xFontName.Buffer);
        }
    }

    xRect.MinX = (int)fX0;
    xRect.MinY = (int)fY0;
    xRect.MaxX = fX1;
    xRect.MaxY = fY1;

    unsigned int uCol = PackColour(m_xActiveTextColour);

    ASURA_TRANSLUCENCY_MODE eTransMode = GetTranslucencyMode();

    if (m_uActiveTextPage && m_uActiveTextHash) {
        pwszText = Asura_HashedLocalisedText::GetString(m_uActiveTextPage, m_uActiveTextHash);
    }

    iFontID = m_iFontID;

    ApplyModifierChanges(uState, xRect, fOffsetX, fOffsetY, fFontScale, uCol, eTransMode, uRenderFlags, &pwszText,
                         iFontID);

    ASURA_TRANSLUCENCY_MODE eOldMode = Asura_Font_System::SetTranslucencyMode(eTransMode);

    Asura_Font_System::SetFont(iFontID);

    if (pwszText) {
        uRenderFlags = (fOffsetX != 0.0f) ? (uRenderFlags | 0x100) : (uRenderFlags | 0x180);
        Asura_Font_System::Print(xRect, fOffsetX, fOffsetY, 1.0f, fFontScale, uCol, uRenderFlags, pwszText);
    }

    Asura_Font_System::SetTranslucencyMode(eOldMode);
}

void Asura_GUIMenu_Element_StatusText::Update(float fElapsedTime)
{
    Asura_GUIMenu_Element_Base::Update(fElapsedTime);
    unsigned int uTextEntryCount = GetTextEntryCount();

    m_xConsoleVar.GetIntValue(m_iCurrentConsoleVarValue);

    m_uActiveTextPage = m_uActiveTextHash = 0;

    for (unsigned int u = 0; u < uTextEntryCount; ++u) {
        const Asura_GUIMenu_StatusText_Info *pxInfo = GetTextEntry(u);
        if (IsStatusConditionMet((Asura_GUIMenu_Display_Condition)pxInfo->m_xDisplayParams.m_eConditionCompare,
                                 pxInfo->m_xDisplayParams.m_iDisplayConditionThreshold, m_iCurrentConsoleVarValue)) {
            m_uActiveTextPage = pxInfo->m_uTextPage;
            m_uActiveTextHash = pxInfo->m_uTextID;
            m_xActiveTextColour = pxInfo->m_xColour;
            break;
        }
    }
}

void Asura_GUIMenu_Element_StatusText::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Element_Base::Copy(pxSource);

    const Asura_GUIMenu_Element_StatusText *pxSourceText = static_cast<const Asura_GUIMenu_Element_StatusText *>(pxSource);

    SetFontByName(pxSourceText->m_xFontName);
    SetFontScale(pxSourceText->GetFontScale());
    SetTextRenderFlags(pxSourceText->GetTextRenderFlags());

    m_xConsoleVar.Copy(&pxSourceText->m_xConsoleVar);

    unsigned int uTextEntryCount = pxSourceText->GetTextEntryCount();

    if (!m_pxTextInfoEntries) {
        AllocateStatusTextArraySpace(uTextEntryCount);
    }

    for (unsigned int u = 0; u < uTextEntryCount; ++u) {
        const Asura_GUIMenu_StatusText_Info *pxInfo = pxSourceText->GetTextEntry(u);
        if (pxInfo) {
            Asura_RGBA xCol = pxInfo->m_xColour;
            AddTextInfo(pxInfo->m_uTextPage, pxInfo->m_uTextID,
                        (Asura_GUIMenu_Display_Condition)pxInfo->m_xDisplayParams.m_eConditionCompare,
                        pxInfo->m_xDisplayParams.m_iDisplayConditionThreshold, xCol);
        }
    }
}

void Asura_GUIMenu_Element_StatusText::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                                           unsigned int uChunkVersion)
{
    char acName[1024];
    unsigned int uStatusTextCount;

    Asura_GUIMenu_Element_Base::ReadFromChunkStream(xStream, pxParent, 0xFFFFFFFF);

    xStream.ReadString(acName, sizeof(acName));
    Asura_String xFontName(acName);
    SetFontByName(xFontName);

    xStream >> m_fFontScale;
    xStream >> m_uTextRenderFlags;

    m_xConsoleVar.ReadFromChunkStream(xStream);

    xStream >> uStatusTextCount;

    AllocateStatusTextArraySpace(uStatusTextCount);

    for (unsigned int u = 0; u < uStatusTextCount; ++u) {
        unsigned int uDispCompare;
        int iThreshold;
        Asura_RGBA xColour;
        unsigned int uTextPage, uTextID;

        xStream >> uDispCompare;
        xStream >> iThreshold;
        if (uChunkVersion >= 1) {
            xStream >> uTextPage;
        } else {
            uTextPage = 0x33155f;
        }
        xStream >> uTextID;
        xStream >> xColour.m_fR;
        xStream >> xColour.m_fG;
        xStream >> xColour.m_fB;
        xStream >> xColour.m_fA;

        AddTextInfo(uTextPage, uTextID, (Asura_GUIMenu_Display_Condition)uDispCompare, iThreshold, xColour);
    }

    ReadAllChildObjects(xStream, this);
}

void Asura_GUIMenu_Element_StatusText::ApplyModifierChanges(unsigned int uStateToMatch, Asura_Bounding_Rectangle &xRect,
                                                            float &fOffsetX, float &fOffsetY, float &fFontScale,
                                                            unsigned int &uColour,
                                                            ASURA_TRANSLUCENCY_MODE &eTranslucencyMode,
                                                            unsigned int &uRenderFlags, const wchar_t **ppwszText,
                                                            int &iFontID)
{
    Asura_GUIMenu_Root *pxParent;
    unsigned int u;
    unsigned int uModifierCount = GetModifierCount();
    Asura_GUIMenu_Modifier *pxMod;
    unsigned int uParentAnim;


    for (u = 0; u < uModifierCount; ++u) {
        pxMod = GetModifier(u);
        if (pxMod) {
            if (pxMod->m_uModifyState & uStateToMatch) {
                switch (pxMod->m_uModifyType) {
                case 1: {
                    Asura_Vector_3 xDeltaPos = pxMod->GetVector3Data();
                    xRect.MinX += xDeltaPos.x;
                    xRect.MinY += xDeltaPos.y;
                    xRect.MaxX += xDeltaPos.x;
                    xRect.MaxY += xDeltaPos.y;
                    break;
                }
                case 2:
                    uColour = PackColour(pxMod->GetColourData());
                    break;
                case 3:
                    eTranslucencyMode = (ASURA_TRANSLUCENCY_MODE)pxMod->GetIntData();
                    break;
                case 4:
                    xRect.MaxX = xRect.MinX + pxMod->GetFloatData();
                    break;
                case 5:
                    xRect.MaxY = xRect.MinY + pxMod->GetFloatData();
                    break;
                case 6:
                    *ppwszText = pxMod->GetUnicodeCharStringData();
                    break;
                case 7:
                    fOffsetX = pxMod->GetFloatData();
                    break;
                case 8:
                    fOffsetY = pxMod->GetFloatData();
                    break;
                case 9:
                    uRenderFlags = pxMod->GetUIntData();
                    break;
                case 10:
                    *ppwszText = Asura_HashedLocalisedText::GetString(m_uActiveTextPage, pxMod->GetUIntData());
                    break;
                case 11:
                    fFontScale = pxMod->GetFloatData();
                    break;
                case 12:
                    iFontID = Asura_Font_System::GetFontHandle(pxMod->GetCharStringData());
                    break;
                case 15: {
                    int iAlpha = uColour >> 24;
                    float fAlphaScale = pxMod->GetFloatData();
                    float fNewAlpha = fAlphaScale * iAlpha;
                    uColour = (uColour & 0x00FFFFFF) | (RoundToInt(fNewAlpha) << 24);
                    break;
                }
                }
            }
        }
    }

    for (u = 0; u < m_uAnimatorCount; ++u) {
        Asura_GUIMenu_Animator *pxAnim = GetAnimator(u);
        ApplyAnimatorChanges(pxAnim, uStateToMatch, xRect, fOffsetX, fOffsetY, fFontScale, uColour, eTranslucencyMode,
                             uRenderFlags, ppwszText, iFontID);
    }

    pxParent = m_pxParent;
    if (pxParent) {
        for (uParentAnim = 0; uParentAnim < pxParent->m_uAnimatorCount; ++uParentAnim) {
            Asura_GUIMenu_Animator *pxAnim = pxParent->GetAnimator(uParentAnim);
            ApplyAnimatorChanges(pxAnim, uStateToMatch, xRect, fOffsetX, fOffsetY, fFontScale, uColour,
                                 eTranslucencyMode, uRenderFlags, ppwszText, iFontID);
        }
    }
}

void Asura_GUIMenu_Element_StatusText::ApplyAnimatorChanges(Asura_GUIMenu_Animator *pxAnim, unsigned int uStateToMatch,
                                                            Asura_Bounding_Rectangle &xRect, float &fOffsetX,
                                                            float &fOffsetY, float &fFontScale, unsigned int &uColour,
                                                            ASURA_TRANSLUCENCY_MODE &eTranslucencyMode, unsigned int &uRenderFlags, const wchar_t **ppwszText,
                                                            int &iFontID)
{
    if (pxAnim->ShouldUseAnimator(uStateToMatch)) {
        switch (pxAnim->GetModifyType()) {
        case 1: {
            Asura_Vector_2 xPos = pxAnim->GetVector2Data();
            xRect.MinX += xPos.x;
            xRect.MinY += xPos.y;
            xRect.MaxX += xPos.x;
            xRect.MaxY += xPos.y;
            break;
        }
        case 2:
            uColour = (uColour & 0xFF000000) | (PackColour(pxAnim->GetRGBAData()) & 0x00FFFFFF);
            break;
        case 15: {
            int iAlpha = uColour >> 24;
            float fAlphaScale = pxAnim->GetFloatData();
            float fNewAlpha = fAlphaScale * iAlpha;
            uColour = (uColour & 0x00FFFFFF) | (RoundToInt(fNewAlpha) << 24);
            break;
        }
        case 16: {
            float fWidth = xRect.MaxX - xRect.MinX;
            fWidth *= pxAnim->GetFloatData();
            xRect.MaxX = xRect.MinX + fWidth;
            break;
        }
        case 17: {
            float fHeight = xRect.MaxY - xRect.MinY;
            fHeight *= pxAnim->GetFloatData();
            xRect.MaxY = xRect.MinY + fHeight;
            break;
        }
        case 7:
            fOffsetX = pxAnim->GetFloatData();
            break;
        case 8:
            fOffsetY = pxAnim->GetFloatData();
            break;
        }
    } else {
        pxAnim->Reset();
    }
}
