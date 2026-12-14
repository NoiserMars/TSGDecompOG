// Localised text: current language (thirteen, each with a two-letter code), string table and string buffer.
// Initialise releases earlier text through Shutdown. Console variable Asura.CurrentLanguage spans 0..12.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_CommandConsole.h"
#include "Asura_LocalisedText.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static const char *g_aszTwoCharCodes[] = {
    "en", "fr", "ge", "it", "sp", "ru", "am", "jp", "du", "po", "da", "fi", "no"
};
static wchar_t **g_pwszLocalisedText;
static char *g_pcStringBuffer;
static unsigned int g_uMaxStrings;
static Asura_LocalisedText_Language g_eCurrentLanguage;
bool Asura_LocalisedText::s_bLocalisedTextOperational;

void Asura_LocalisedText::Initialise(unsigned int uLanguage)
{
    Shutdown();
    s_bLocalisedTextOperational = true;
    g_eCurrentLanguage = (Asura_LocalisedText_Language)uLanguage;
    Asura_CommandConsole::AddVar(L"Asura.CurrentLanguage", (int *)&g_eCurrentLanguage, 0, 12,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

void Asura_LocalisedText::Shutdown()
{
    if (s_bLocalisedTextOperational) {
        delete[] g_pcStringBuffer;
        g_pcStringBuffer = 0;
        delete[] g_pwszLocalisedText;
        g_pwszLocalisedText = 0;
        s_bLocalisedTextOperational = false;
    }
}

Asura_LocalisedText_Language Asura_LocalisedText::GetCurrentLanguage()
{
    return g_eCurrentLanguage;
}

const char *Asura_LocalisedText::GetTwoCharCodeForCurLang()
{
    return g_aszTwoCharCodes[g_eCurrentLanguage];
}

const char *Asura_LocalisedText::GetTwoCharCodeForLang(Asura_LocalisedText_Language eLanguage)
{
    return g_aszTwoCharCodes[eLanguage];
}

char *Asura_LocalisedText::AllocateStringBuffer(unsigned int uSize)
{
    g_pcStringBuffer = new char[uSize];
    return g_pcStringBuffer;
}

bool Asura_LocalisedText::AllocateStringPtrArray(unsigned int uSizeReqd)
{
    g_pwszLocalisedText = new wchar_t *[uSizeReqd];
    if (!g_pwszLocalisedText)
        return false;
    g_uMaxStrings = uSizeReqd;
    for (unsigned int u = 0; u < g_uMaxStrings; u++)
        g_pwszLocalisedText[u] = 0;
    return true;
}

bool Asura_LocalisedText::AddString(int iIndex, wchar_t *pwszString)
{
    if (iIndex > g_uMaxStrings)
        return false;
    if (g_pwszLocalisedText[iIndex])
        return false;
    g_pwszLocalisedText[iIndex] = pwszString;
    return true;
}
