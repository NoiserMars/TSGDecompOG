// Credits screen. Entries from the credits text page scroll up on their own or pushed by the stick. String 0 of
// the page can hold the entry count, else strings are counted. An entry can request its place in the list and
// gets moved there.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_Credits_System.h"
#include "Simp_Menus.h"
#include "Asura_Font_System.h"
#include "Asura_Bounding_Rectangle.h"
#include "Asura_HashedLocalisedText.h"
#include "Asura_Hash.h"
#include "Asura_String.h"
#include "Asura_Viewport.h"
#include "Asura_UserInput.h"
#include "Asura_Timers.h"
#include "Asura_Maths_Scalar.h"

extern "C" int atoi(const char *);

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Longest line the credits draw, and the line GetTextLine read last.
#define SIMP_CREDITS_MAX_LINE_LENGTH 30
static wchar_t s_wszTextLine[SIMP_CREDITS_MAX_LINE_LENGTH + 1];

float Simp_Credits_Line::s_afScale[NUM_TEXT_TYPES] = { 0.6f, 0.8f, 1.0f };
float Simp_Credits_Line::s_afLineSpacing[NUM_TEXT_TYPES] = { 0.0f, 20.0f, 40.0f };
unsigned int Simp_Credits_Line::s_aeLineFormat[NUM_TEXT_TYPES] = { 0x2084, 0x2084, 0x2084 };
unsigned int Simp_Credits_Line::s_auColour[NUM_TEXT_TYPES] = { 0xffd0d0d0, 0xffd02020, 0xffd02020 };
unsigned int Simp_Credits_Line::s_uTextPage = Asura_GetHashID("Menu\\Menu");

Simp_Credits_Line *Simp_Credits_System::s_paxCreditsData;
unsigned int Simp_Credits_System::s_uNumCredits;
float Simp_Credits_System::s_fFirstPos;
float Simp_Credits_System::s_fLastPos;
float Simp_Credits_System::s_fEndPos;
bool Simp_Credits_System::s_bInitialised;
bool Simp_Credits_System::s_bBackwards;
bool Simp_Credits_System::s_bAutoScroll = true;
bool Simp_Credits_System::s_bAllPlatforms;
bool Simp_Credits_System::s_bSorted = true;
bool Simp_Credits_System::s_bSystemDisabled;

// The part of the screen the credits scroll through.
static inline Asura_Bounding_Rectangle GetCreditsRect()
{
    return Asura_Bounding_Rectangle(0.0f, 64.0f, (float)Asura_Viewport::Width - 30.0f, (float)Asura_Viewport::Height - 100.0f);
}

// Reads a decimal number of up to eleven digits and steps past it.
static bool GetNumber(const wchar_t *&pwszText, unsigned int &uNumber)
{
    if (!pwszText)
    {
        return false;
    }

    char szNumber[12];
    int iNumDigits = 0;

    while (iNumDigits < 11)
    {
        wchar_t wChar = *pwszText;
        if (wChar & 0xff00)
        {
            break;
        }

        char cChar = (char)wChar;
        if (cChar < '0' || cChar > '9')
        {
            break;
        }

        szNumber[iNumDigits] = cChar;
        ++iNumDigits;
        ++pwszText;
    }

    if (iNumDigits == 0)
    {
        return false;
    }

    szNumber[iNumDigits] = 0;
    uNumber = atoi(szNumber);
    return true;
}

// Reads a line's prefixes: #n# (the entry's place) or #WII# (Wii-only line), then - (body text) and + or ++ (a
// heading or a title).
static void GetPrefixes(const wchar_t *&pwszText, int &iIndex, Simp_Credits_Line::TextType &eType, bool &bVisible)
{
    while (*pwszText == ' ')
    {
        ++pwszText;
    }

    if (*pwszText == '#')
    {
        ++pwszText;

        if ((pwszText[0] == 'W' || pwszText[0] == 'w') && (pwszText[1] == 'I' || pwszText[1] == 'i') &&
            (pwszText[2] == 'I' || pwszText[2] == 'i'))
        {
            if (Simp_Menus::s_ePlatform != SIMP_MENU_PLATFORM_WII)
            {
                bVisible = false;
            }

            pwszText += 3;
        }
        else
        {
            unsigned int uNumber = 0;
            if (GetNumber(pwszText, uNumber))
            {
                iIndex = uNumber;
            }
        }

        if (*pwszText == '#')
        {
            ++pwszText;
        }

        while (*pwszText == ' ')
        {
            ++pwszText;
        }
    }

    int iNumPlus = 0;

    while (*pwszText == '-')
    {
        eType = Simp_Credits_Line::TEXT_NORMAL;
        ++pwszText;
    }

    while (*pwszText == '+')
    {
        ++iNumPlus;
        ++pwszText;
    }

    if (iNumPlus != 1)
    {
        if (iNumPlus != 0)
        {
            eType = Simp_Credits_Line::TEXT_TITLE;
        }
    }
    else
    {
        eType = Simp_Credits_Line::TEXT_HEADING;
    }
}

// Copies the next line to draw into s_wszTextLine, breaking at a line end or, past the longest length, at the last
// space. Skips lines that aren't for this platform. Returns false at the end of the text.
static bool GetTextLine(const wchar_t *&pwszText, int &iIndex, Simp_Credits_Line::TextType &eType, bool &bVisible)
{
    if (!pwszText)
    {
        s_wszTextLine[0] = 0;
        return false;
    }

    while (*pwszText)
    {
        GetPrefixes(pwszText, iIndex, eType, bVisible);

        wchar_t *pwszOut = s_wszTextLine;
        int iLength = 0;
        int iLastSpace = -1;
        const wchar_t *pwszLastSpace = 0;
        bool bEndOfLine = false;

        while (*pwszText)
        {
            wchar_t wChar = *pwszText;

            if (wChar == 10u || wChar == 13u)
            {
                wchar_t wNext = pwszText[1];
                if (wChar != wNext && (wNext == 10u || wNext == 13u))
                {
                    ++pwszText;
                }

                ++pwszText;
                bEndOfLine = true;
                break;
            }

            if (wChar == ' ')
            {
                iLastSpace = iLength;
                pwszLastSpace = pwszText;
            }

            *pwszOut = wChar == 160u ? ' ' : wChar;
            ++iLength;
            ++pwszOut;
            ++pwszText;

            if (iLength >= SIMP_CREDITS_MAX_LINE_LENGTH && *pwszText != 0 && *pwszText != 13u && *pwszText != 10u)
            {
                if (pwszLastSpace)
                {
                    pwszText = pwszLastSpace;
                    iLength = iLastSpace;
                }

                break;
            }
        }

        while (iLength > 0 && s_wszTextLine[iLength - 1] == ' ')
        {
            --iLength;
        }

        if (bEndOfLine && iLength == 0)
        {
            s_wszTextLine[iLength++] = ' ';
        }

        if (iLength != 0 && (bVisible || Simp_Credits_System::s_bAllPlatforms))
        {
            s_wszTextLine[iLength] = 0;
            return true;
        }

        if (bEndOfLine)
        {
            bVisible = true;
        }
    }

    s_wszTextLine[0] = 0;
    return false;
}

static inline bool HasText(const Simp_Credits_Line &xLine)
{
    return xLine.m_uTextHash != 0;
}

inline const wchar_t *Simp_Credits_Line::GetText() const
{
    if (!HasText(*this))
    {
        return 0;
    }

    return m_uTextHash == 0 ? 0 : Asura_HashedLocalisedText::GetString(s_uTextPage, m_uTextHash);
}

// Points an entry at string number uIndex of the credits and reads the place its prefix asks for.
static inline void SetIndex(Simp_Credits_Line &xLine, unsigned int uIndex)
{
    char szName[32];
    Asura_PrintfToBfr(szName, "MENU_CREDITS_%02d", 32, true, uIndex);
    xLine.m_uTextHash = Asura_GetHashID(szName);
    if (!Asura_HashedLocalisedText::IsValidString(Simp_Credits_Line::s_uTextPage, xLine.m_uTextHash))
    {
        xLine.m_uTextHash = 0;
    }

    xLine.m_iSortIndex = -1;
    Simp_Credits_Line::TextType eType = Simp_Credits_Line::TEXT_NORMAL;
    bool bVisible = true;
    const wchar_t *pwszText = xLine.GetText();
    while (GetTextLine(pwszText, xLine.m_iSortIndex, eType, bVisible))
    {
    }
}

inline void Simp_Credits_Line::CalculateHeight()
{
    m_fHeight = 0.0f;
    int iIndex = -1;
    TextType eType = TEXT_NORMAL;
    bool bVisible = true;
    const wchar_t *pwszText = GetText();
    while (GetTextLine(pwszText, iIndex, eType, bVisible))
    {
        m_fHeight += Asura_Font_System::GetHeightOfText(s_wszTextLine, 0, 0.0f, s_afScale[eType], s_aeLineFormat[eType]);
    }

    m_fUnused = 0.0f;
}

// Space left above the entry: the spacing of its first line's text type.
inline float Simp_Credits_Line::GetSpacing() const
{
    int iIndex = -1;
    TextType eType = TEXT_NORMAL;
    bool bVisible = true;
    const wchar_t *pwszText = GetText();
    if (GetTextLine(pwszText, iIndex, eType, bVisible))
    {
        return s_afLineSpacing[eType];
    }

    return 0.0f;
}

Simp_Credits_Line::Simp_Credits_Line() : m_uTextHash(0), m_fUnused(0.0f), m_fHeight(0.0f), m_iSortIndex(-1)
{
}

// Draws the entry's lines that are on the screen, one under the other.
void Simp_Credits_Line::Render(float fScrollPos)
{
    Asura_Bounding_Rectangle xRect = GetCreditsRect();
    float fY = m_fPos - fScrollPos;
    int iIndex = -1;
    TextType eType = TEXT_NORMAL;
    bool bVisible = true;
    const wchar_t *pwszText = GetText();

    while (GetTextLine(pwszText, iIndex, eType, bVisible))
    {
        float fScale = s_afScale[eType];
        unsigned int uFormat = s_aeLineFormat[eType];
        float fHeight = Asura_Font_System::GetHeightOfText(s_wszTextLine, 0, 0.0f, fScale, uFormat);

        if (fY + fHeight >= 0.0f && fY < Asura_Maths::Abs(xRect.MaxY - xRect.MinY))
        {
            Asura_Font_System::Print(xRect, 0.0f, fY, 0.0f, fScale, s_auColour[eType], uFormat, s_wszTextLine);
        }

        fY += fHeight;
    }
}

// Resets the scroll to the start, scrolling forwards on its own.
static inline void ResetScroll()
{
    Simp_Credits_System::s_fFirstPos = 0.0f;
    Simp_Credits_System::s_fLastPos = Simp_Credits_System::s_fFirstPos + ((float)Asura_Viewport::Height - 100.0f - 64.0f);
    Simp_Credits_System::s_fEndPos = 0.0f;
    Simp_Credits_System::s_bBackwards = false;
    Simp_Credits_System::s_bAutoScroll = true;
    Simp_Credits_System::s_bSorted = false;
}

void Simp_Credits_System::Initialise()
{
    if (!s_bInitialised)
    {
        ResetScroll();
        s_bInitialised = true;
    }
}

void Simp_Credits_System::Shutdown()
{
    if (s_bInitialised)
    {
        delete[] s_paxCreditsData;
        s_paxCreditsData = 0;
        s_uNumCredits = 0;
        ResetScroll();
        s_bInitialised = false;
    }
}

// Starts the credits of a text page.
void Simp_Credits_System::Start(unsigned int uTextPageHash)
{
    s_bAllPlatforms = false;
    Simp_Credits_Line::s_uTextPage = uTextPageHash;
    ResetScroll();
    RefreshData();
}

void Simp_Credits_System::End()
{
    ResetScroll();
    delete[] s_paxCreditsData;
    s_paxCreditsData = 0;
    s_uNumCredits = 0;
}

// Scrolls the credits. The stick speeds the scroll up or reverses it. The scroll wraps at either end.
void Simp_Credits_System::Update()
{
    if (s_uNumCredits == 0)
    {
        return;
    }

    if (s_bSystemDisabled)
    {
        float fUnused = s_fFirstPos;
        return;
    }

    float fAxis = Asura_UserInput::GetAxisValue(4) + Asura_UserInput::GetAxisValue(6);
    float fSpeed = s_bBackwards ? -1.0f : 1.0f;

    if (fAxis < -0.25f)
    {
        s_bBackwards = true;
        fSpeed = 1.0f + 4.0f * (fAxis - 0.25f);
    }
    else if (fAxis > 0.25f)
    {
        s_bBackwards = false;
        fSpeed = 4.0f * (0.25f + fAxis) - 1.0f;
    }

    if (Asura_Timers::GetSystemPause())
    {
        return;
    }

    s_fFirstPos += fSpeed;
    s_fLastPos += fSpeed;

    if (s_fFirstPos < 0.0f)
    {
        s_fFirstPos = s_fEndPos - ((float)Asura_Viewport::Height - 100.0f - 64.0f);
        s_fLastPos = s_fEndPos;
    }
    else if (s_fLastPos > s_fEndPos)
    {
        s_fFirstPos = 0.0f;
        s_fLastPos = s_fFirstPos + ((float)Asura_Viewport::Height - 100.0f - 64.0f);
    }
}

void Simp_Credits_System::Render()
{
    if (s_bSystemDisabled)
    {
        return;
    }

    for (unsigned int u = 0; u < s_uNumCredits; ++u)
    {
        Simp_Credits_Line &xLine = s_paxCreditsData[u];
        if (xLine.m_fPos + xLine.m_fHeight >= s_fFirstPos && xLine.m_fPos <= s_fLastPos)
        {
            xLine.Render(s_fFirstPos);
        }
    }
}

// Entry count: the number in string 0 of the page, else the number of strings found from 1 on.
static inline unsigned int CountCredits()
{
    unsigned int uNumCredits = 0;
    Simp_Credits_Line xLine;

    SetIndex(xLine, 0);
    const wchar_t *pwszText = xLine.GetText();
    GetNumber(pwszText, uNumCredits);

    if (uNumCredits == 0)
    {
        for (;;)
        {
            SetIndex(xLine, uNumCredits + 1);
            if (!xLine.GetText())
            {
                break;
            }

            ++uNumCredits;
        }
    }

    return uNumCredits;
}

// Re-reads the credits: counts and measures entries, moves each to its requested place, stacks them using each
// entry's first-line spacing.
void Simp_Credits_System::RefreshData()
{
    delete[] s_paxCreditsData;
    s_paxCreditsData = 0;
    s_fEndPos = 0.0f;

    s_uNumCredits = CountCredits();
    if (s_uNumCredits == 0)
    {
        return;
    }

    s_paxCreditsData = new Simp_Credits_Line[s_uNumCredits];
    if (!s_paxCreditsData)
    {
        s_uNumCredits = 0;
        return;
    }

    for (unsigned int u = 0; u < s_uNumCredits; ++u)
    {
        Simp_Credits_Line &xEntry = s_paxCreditsData[u];
        SetIndex(xEntry, u + 1);
        xEntry.CalculateHeight();
    }

    for (unsigned int u = 0; u < s_uNumCredits; ++u)
    {
        Simp_Credits_Line &xEntry = s_paxCreditsData[u];
        unsigned int uIndex = xEntry.m_iSortIndex;
        xEntry.m_iSortIndex = -1;

        if ((int)uIndex >= 0 && uIndex < s_uNumCredits && uIndex != u)
        {
            Simp_Credits_Line xTemp = xEntry;

            if (uIndex < u)
            {
                for (unsigned int v = u; v > uIndex; --v)
                {
                    s_paxCreditsData[v] = s_paxCreditsData[v - 1];
                }
            }
            else
            {
                for (unsigned int v = u; v < uIndex; ++v)
                {
                    s_paxCreditsData[v] = s_paxCreditsData[v + 1];
                }
            }

            s_paxCreditsData[uIndex] = xTemp;
        }
    }

    float fScreenHeight = (float)Asura_Viewport::Height - 100.0f - 64.0f;
    float fPos = fScreenHeight;

    for (unsigned int u = 0; u < s_uNumCredits; ++u)
    {
        Simp_Credits_Line &xEntry = s_paxCreditsData[u];

        if (u != 0)
        {
            fPos += xEntry.GetSpacing();
        }

        xEntry.m_fPos = fPos;
        fPos += xEntry.m_fHeight;
    }

    s_fEndPos = fPos + fScreenHeight;
}
