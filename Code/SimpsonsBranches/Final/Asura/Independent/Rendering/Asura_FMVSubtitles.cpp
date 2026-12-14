// FMV subtitles. Each shows its text from its start to its end time. Long texts are split into pages at literal "\n"
// sequences; the page shown is the one holding the character proportional to the elapsed time, copied into
// s_wszBuffer, fading in / out over a quarter second at its own start and end. Text starting with '}' is always shown,
// otherwise the project decides. Text page hash 0x25c2af8a is "Cutscene".
// NOTE: this file is built without file-level deferred inlining, so RenderSubtitleByTime calls the later
// RenderSubtitle instead of inlining it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_FMVSubtitles.h"
#include "Asura_Bounding_Rectangle.h"
#include "Asura_HashedLocalisedText.h"
#include "Asura_Font_System.h"
#include "Asura_Render.h"
#include "MSL_wstring.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

int Asura_FMVSubtitles::s_iNumSubtitles;
Asura_FMVSubtitle *Asura_FMVSubtitles::s_pxSubtitles;
wchar_t Asura_FMVSubtitles::s_wszBuffer[768];

void Asura_FMVSubtitles::Initialise()
{
}

void Asura_FMVSubtitles::Shutdown()
{
    free(s_pxSubtitles);
    s_pxSubtitles = 0;
    s_iNumSubtitles = 0;
}

const wchar_t *Asura_FMVSubtitles::GetSubtitleByTime(float fTime, float &fAlpha)
{
    wchar_t *pwszOut;
    wchar_t wc;
    Asura_FMVSubtitle *pxSubtitle = 0;
    Asura_FMVSubtitle *pxCandidate = s_pxSubtitles;
    for (int i = 0; i < s_iNumSubtitles; i++, pxCandidate++) {
        if (fTime >= pxCandidate->m_fStartTime && fTime < pxCandidate->m_fEndTime) {
            pxSubtitle = pxCandidate;
            break;
        }
    }
    if (!pxSubtitle || !pxSubtitle->m_uTextID)
        return 0;
    wchar_t *pwszText = (wchar_t *)Asura_HashedLocalisedText::GetString(0x25c2af8a, pxSubtitle->m_uTextID);    // "Cutscene"
    int iLength = wcslen(pwszText);
    if (!iLength)
        return 0;
    float fStart = pxSubtitle->m_fStartTime;
    float fDuration = pxSubtitle->m_fEndTime - fStart;
    float fElapsed = fTime - fStart;
    int iCharacter = (int)(fElapsed * iLength / fDuration > 0.0f ? 0.5f + fElapsed * iLength / fDuration
                                                                  : fElapsed * iLength / fDuration - 0.5f);
    if (iCharacter >= iLength)
        return 0;
    wchar_t *pwsz = pwszText + iCharacter;
    while (iCharacter > 0 && !(pwsz[0] == L'\\' && pwsz[1] == L'n')) {
        pwsz--;
        iCharacter--;
    }
    int iPageStart = iCharacter;
    if (iCharacter > 1)
        iCharacter -= 2;
    pwsz = pwszText + iPageStart;
    while (pwsz[0] == L'\\' && pwsz[1] == L'n') {
        pwsz += 2;
        iPageStart += 2;
    }
    pwsz = pwszText + iPageStart;
    int iCount = 0;
    pwszOut = s_wszBuffer;
    while ((wc = *pwsz) != 0 && !(wc == L'\\' && pwsz[1] == L'n')) {
        if (iCount >= 767)
            break;
        *pwszOut = wc;
        pwsz++;
        pwszOut++;
        iCount++;
    }
    s_wszBuffer[iCount] = 0;
    float fPageStart = fDuration * iCharacter / iLength;
    float fPageEnd = fDuration * (iCount + iPageStart) / iLength;
    float fFromStart = fElapsed - fPageStart;
    float fToEnd = fPageEnd - fElapsed;
    float fNearest = fFromStart < fToEnd ? fFromStart : fToEnd;
    fAlpha = 1.0f < fNearest / 0.25f ? 1.0f : fNearest / 0.25f;
    return s_wszBuffer;
}

void Asura_FMVSubtitles::RenderSubtitleByTime(float fTime)
{
    float fAlpha = 1.0f;
    const wchar_t *pwszText = GetSubtitleByTime(fTime, fAlpha);
    if (pwszText)
        RenderSubtitle(pwszText, fAlpha);
}

void Asura_FMVSubtitles::RenderSubtitle(const wchar_t *pwszText, float fAlpha)
{
    if (*pwszText == L'}')
        pwszText++;
    else if (!Project_ShouldDisplaySubtitles())
        return;
    unsigned int uFlags = ASURA_TEXTFORMAT_CENTREJUSTIFIED;
    Asura_Bounding_Rectangle xRect;
    PlatformProject_GetBoundingRect(pwszText, xRect, uFlags);
    Asura_Font_System::SetFont(PlatformProject_GetFontHandleForSubtitles());
    unsigned int uFormat = uFlags | (ASURA_TEXTFORMAT_RELATIVEPOSITION | ASURA_TEXTFORMAT_WORDWRAP |
                                     ASURA_TEXTFORMAT_RELATIVETORECT | 0x8000);
    unsigned int uColour = Project_GetTextARGB();
    float fTextAlpha = (float)(Project_GetTextARGB() >> 24);
    fTextAlpha *= fAlpha;
    uColour &= 0x00ffffff;
    uColour |= (int)(fTextAlpha > 0.0f ? 0.5f + fTextAlpha : fTextAlpha - 0.5f) << 24;
    Asura_Font_System::PrintLongString(pwszText, &xRect, 0.0f, 0.0f, 0.8f, PlatformProject_GetFontScale(), uColour,
                                       uFormat);
    Asura_Render::Platform_FlushDisplay();
}
