// GUI text element. Prints a wide string (its own, or a localised one by page and ID) through the font system inside
// its rect. With a non-zero scroll rate, a string wider than the rect scrolls and repeats after g_wszScrollPadText.
// For an element crossing the screen centre, Render turns the widescreen offset off and restores it afterwards.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_RGBA_Packing.h"
#include "Asura_Bounding_Rectangle.h"
#include "Asura_Font_System.h"
#include "Asura_HashedLocalisedText.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Render.h"
#include "Asura_Viewport.h"
#include "Asura_Timers.h"
#include "MSL_math.h"
#include "MSL_wstring.h"
#include "Asura_String.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Padding printed between repeats of a scrolling string.
const wchar_t *g_wszScrollPadText = L"  ---  ";

// Get / set the render's widescreen-offset flag; setting a new value flushes the display first.
static inline const bool &TextOffsetForWidescreen()
{
    return Asura_Render::s_bOffsetForWidescreen;
}

static inline void SetTextOffsetForWidescreen(bool bOffset)
{
    if (Asura_Render::s_bOffsetForWidescreen != bOffset)
        Asura_Render::Platform_FlushDisplay();
    Asura_Render::s_bOffsetForWidescreen = bOffset;
}

Asura_GUIMenu_Element_Text::Asura_GUIMenu_Element_Text()
    : m_pwszText(0), m_uMaxTextCharsInclNull(0), m_iFontID(-1), m_uTextID(0), m_uTextPageHash(0x33155f),
      m_fOffsetX(0.0f), m_fOffsetY(0.0f), m_fFontScale(1.0f), m_uTextRenderFlags(0x80), m_fScrollRate(0.0f),
      m_fScrollOffset(0.0f), m_fLineSpacing(1.0f)
{
    m_uType = ASURA_GUIMENU_TYPEID_ELEMENT_TEXT;
}

Asura_GUIMenu_Element_Text::~Asura_GUIMenu_Element_Text()
{
    ClearText();
}

void Asura_GUIMenu_Element_Text::Render(unsigned int uState)
{
    Asura_GUIMenu_Element_Base::Render(uState);
}

void Asura_GUIMenu_Element_Text::Render(unsigned int uState, float fX0, float fY0, float fX1, float fY1)
{
    bool bOldOffsetForWidescreen = Asura_Render::s_bOffsetForWidescreen;
    if (TextOffsetForWidescreen()) {
        float fCentreX = Asura_Viewport::CentreX;
        bool bCrossesCentre = false;
        if (m_xWorldPos.x < fCentreX) {
            Asura_GUIMenu_Dims xDims = GetDims();
            if (m_xWorldPos.x + xDims.width > fCentreX) {
                bCrossesCentre = true;
            }
        }
        if (bCrossesCentre) {
            SetTextOffsetForWidescreen(false);
        }
    }

    Asura_Bounding_Rectangle xRect;
    const wchar_t *pwszText = 0;
    float fFontScale = m_fFontScale;
    unsigned int uTextID = m_uTextID;
    float fOffsetX = m_fOffsetX;
    float fOffsetY = m_fOffsetY;
    unsigned int uRenderFlags = m_uTextRenderFlags;
    float fScrollRate = m_fScrollRate;
    float fLineSpacing = m_fLineSpacing;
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

    unsigned int uCol = PackColour(GetColour());

    ASURA_TRANSLUCENCY_MODE eTransMode = GetTranslucencyMode();

    if (m_pwszText) {
        pwszText = m_pwszText;
    } else if (uTextID) {
        pwszText = Asura_HashedLocalisedText::GetString(m_uTextPageHash, uTextID);
    }

    iFontID = m_iFontID;

    ApplyModifierChanges(uState, xRect, fScrollRate, fOffsetX, fOffsetY, fFontScale, uCol, eTransMode, uRenderFlags,
                         &pwszText, iFontID);

    ASURA_TRANSLUCENCY_MODE eOldMode = Asura_Font_System::SetTranslucencyMode(eTransMode);

    Asura_Font_System::SetFont(iFontID);

    if (pwszText) {
        bool bScrolling = false;
        float fStringWidth = 0.0f;
        float fPadWidth = fStringWidth;
        if (fScrollRate != 0.0f || m_fScrollOffset != 0.0f) {
            fStringWidth = Asura_Font_System::GetWidthOfString(pwszText, fFontScale, 0xffffffff);
            float fRectWidth = xRect.MaxX - xRect.MinX;
            if (fStringWidth <= fRectWidth || fRectWidth < 1.0f) {
                m_fScrollOffset = 0.0f;
            } else {
                m_fScrollOffset += fScrollRate * Asura_Timers::GetFrameTime();
                fPadWidth = Asura_Font_System::GetWidthOfString(g_wszScrollPadText, fFontScale, 0xffffffff);
                m_fScrollOffset = fmod(m_fScrollOffset, fStringWidth + fPadWidth);
                bScrolling = true;
                fOffsetX = -m_fScrollOffset;
            }
        }

        if (bScrolling) {
            uRenderFlags = (uRenderFlags | 0x100) & ~0x4;
            Asura_Font_System::Print(xRect, fOffsetX, fOffsetY, fLineSpacing, fFontScale, uCol, uRenderFlags, pwszText);
            fOffsetX += fStringWidth;
            Asura_Font_System::Print(xRect, fOffsetX, fOffsetY, fLineSpacing, fFontScale, uCol, uRenderFlags,
                                     g_wszScrollPadText);
            fOffsetX += fPadWidth;
            Asura_Font_System::Print(xRect, fOffsetX, fOffsetY, fLineSpacing, fFontScale, uCol, uRenderFlags, pwszText);
        } else {
            uRenderFlags |= 0x100;
            if (fOffsetX != 0.0f) {
                uRenderFlags &= ~0x80;
            }
            Asura_Font_System::Print(xRect, fOffsetX, fOffsetY, fLineSpacing, fFontScale, uCol, uRenderFlags, pwszText);
        }
    }

    Asura_Font_System::SetTranslucencyMode(eOldMode);

    SetTextOffsetForWidescreen(bOldOffsetForWidescreen);
}

void Asura_GUIMenu_Element_Text::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Element_Base::Copy(pxSource);

    const Asura_GUIMenu_Element_Text *pxSourceText = static_cast<const Asura_GUIMenu_Element_Text *>(pxSource);
    const char *szFontName = pxSourceText->m_xFontName.Buffer;

    SetFontByName(szFontName);
    m_uTextPageHash = pxSourceText->m_uTextPageHash;
    if (pxSourceText->m_pwszText) {
        SetText(pxSourceText->m_pwszText);
    } else {
        SetTextID(pxSourceText->m_uTextID);
    }
    m_fFontScale = pxSourceText->m_fFontScale;
    m_uTextRenderFlags = pxSourceText->m_uTextRenderFlags;
    m_fOffsetX = pxSourceText->m_fOffsetX;
    m_fOffsetY = pxSourceText->m_fOffsetY;
    m_fScrollRate = pxSourceText->m_fScrollRate;
}

// Sets the text from a narrow string: widened into a temporary buffer, then copied.
void Asura_GUIMenu_Element_Text::SetText(const Asura_String &xText)
{
    wchar_t *pwszText = (wchar_t *)malloc((xText.LengthInCharacters + 1) * sizeof(wchar_t));
    if (pwszText) {
        Asura_PrintfToBfr(pwszText, L"%s", xText.LengthInCharacters + 1, true, xText.Buffer);
        SetText(pwszText);
        free(pwszText);
    }
}

void Asura_GUIMenu_Element_Text::SetText(const wchar_t *pwszTextString)
{
    if (pwszTextString) {
        unsigned int uLength = wcslen(pwszTextString) + 1;
        if (m_uMaxTextCharsInclNull < uLength) {
            ClearText();
            m_pwszText = (wchar_t *)malloc(uLength * sizeof(wchar_t));
            m_uMaxTextCharsInclNull = uLength;
        }
        wcscpy(m_pwszText, pwszTextString);
    }
}

void Asura_GUIMenu_Element_Text::ClearText()
{
    if (m_pwszText) {
        free(m_pwszText);
        m_pwszText = 0;
        m_uMaxTextCharsInclNull = 0;
    }
}

wchar_t *Asura_GUIMenu_Element_Text::GetText() const
{
    return m_pwszText;
}

unsigned int Asura_GUIMenu_Element_Text::GetTextID() const
{
    return m_uTextID;
}

void Asura_GUIMenu_Element_Text::SetTextID(unsigned int uTextID)
{
    m_uTextID = uTextID;
    ClearText();
}

wchar_t *Asura_GUIMenu_Element_Text::GetTextUsingTextID() const
{
    return Asura_HashedLocalisedText::GetString(m_uTextPageHash, m_uTextID);
}

void Asura_GUIMenu_Element_Text::SetFontByName(const char *szFontName)
{
    m_xFontName = szFontName;
    m_iFontID = -1;
}

int Asura_GUIMenu_Element_Text::GetFontID() const
{
    return m_iFontID;
}

void Asura_GUIMenu_Element_Text::SetTextRenderFlag(unsigned int uFlag, bool bSet)
{
    if (bSet) {
        m_uTextRenderFlags |= uFlag;
    } else {
        m_uTextRenderFlags &= ~uFlag;
    }
}

void Asura_GUIMenu_Element_Text::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                                     unsigned int uChunkVersion)
{
    char acName[1024];
    wchar_t wszName[1024];
    Asura_String xFontName;

    Asura_GUIMenu_Element_Base::ReadFromChunkStream(xStream, pxParent, 0xFFFFFFFF);

    if (uChunkVersion < 6) {
        if (uChunkVersion < 4) {
            xStream.ReadString(acName, sizeof(acName));
        } else {
            unsigned int u, uCharCount;
            xStream >> uCharCount;
            wszName[0] = 0;
            for (u = 0; u < uCharCount; ++u) {
                xStream >> wszName[u];
                wszName[u + 1] = 0;
            }
        }

        if (uChunkVersion < 4) {
            Asura_PrintfToBfr(wszName, L"%s", 1024, true, acName);
        }

        if (wszName[0]) {
            SetText(wszName);
        }
    }

    if (uChunkVersion >= 6) {
        xStream >> m_uTextPageHash;
    }

    if (uChunkVersion >= 2) {
        unsigned int uTextID;
        xStream >> uTextID;
        if (uTextID) {
            SetTextID(uTextID);
        }
    }

    xStream.ReadString(acName, sizeof(acName));
    xFontName = acName;
    SetFontByName(xFontName.Buffer);

    if (uChunkVersion >= 1) {
        xStream >> m_fFontScale;
    }
    if (uChunkVersion >= 3) {
        xStream >> m_uTextRenderFlags;
    }
    if (uChunkVersion < 5) {
        m_uTextRenderFlags |= 0x80;
    }
    if (uChunkVersion >= 5) {
        xStream >> m_fScrollRate;
    }
    if (uChunkVersion >= 7) {
        xStream >> m_fLineSpacing;
    }

    ReadAllChildObjects(xStream, this);
}

void Asura_GUIMenu_Element_Text::ApplyModifierChanges(unsigned int uStateToMatch, Asura_Bounding_Rectangle &xRect,
                                                      float &fScrollRate, float &fOffsetX, float &fOffsetY,
                                                      float &fFontScale, unsigned int &uColour,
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
                    *ppwszText = Asura_HashedLocalisedText::GetString(m_uTextPageHash, pxMod->GetUIntData());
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
                case 18:
                    fScrollRate = pxMod->GetFloatData();
                    break;
                }
            }
        }
    }

    for (u = 0; u < m_uAnimatorCount; ++u) {
        Asura_GUIMenu_Animator *pxAnim = GetAnimator(u);
        ApplyAnimatorChanges(pxAnim, uStateToMatch, xRect, fScrollRate, fOffsetX, fOffsetY, fFontScale, uColour,
                             eTranslucencyMode, uRenderFlags, ppwszText, iFontID);
    }

    pxParent = m_pxParent;
    if (pxParent) {
        for (uParentAnim = 0; uParentAnim < pxParent->m_uAnimatorCount; ++uParentAnim) {
            Asura_GUIMenu_Animator *pxAnim = pxParent->GetAnimator(uParentAnim);
            ApplyAnimatorChanges(pxAnim, uStateToMatch, xRect, fScrollRate, fOffsetX, fOffsetY, fFontScale, uColour,
                                 eTranslucencyMode, uRenderFlags, ppwszText, iFontID);
        }
    }
}

void Asura_GUIMenu_Element_Text::ApplyAnimatorChanges(Asura_GUIMenu_Animator *pxAnim, unsigned int uStateToMatch,
                                                      Asura_Bounding_Rectangle &xRect, float &fScrollRate,
                                                      float &fOffsetX, float &fOffsetY, float &fFontScale,
                                                      unsigned int &uColour, ASURA_TRANSLUCENCY_MODE &eTranslucencyMode, unsigned int &uRenderFlags,
                                                      const wchar_t **ppwszText, int &iFontID)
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
        case 18:
            fScrollRate = pxAnim->GetFloatData();
            break;
        case 11:
            fFontScale *= pxAnim->GetFloatData();
            break;
        }
    } else {
        pxAnim->Reset();
    }
}
