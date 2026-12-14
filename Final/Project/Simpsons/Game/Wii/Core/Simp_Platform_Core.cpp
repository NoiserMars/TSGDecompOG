// Wii half of the TSG core. Early and late set-up (random seed, game font, two controllers), the level file
// extension and the game language.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Platform_Core.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// The level whose localised file proves a language is installed.
static const char *szLANGUAGE_PATH_PREFIX_TO_TEST_FOR = "envs/01_LOC.";

void Simp_Core::Platform_EarlyInitialise()
{
    Asura_Random::s_xSeededGenerator.m_xGenerator.m_iLow = 0;
    Asura_Random::s_xSeededGenerator.m_xGenerator.m_iHigh = -1;
    Asura_Texture_Management::LoadAsuraFileUsingResetGroup("graphics/simpfont.asrBE", 1);
}

void Simp_Core::Platform_LateInitialise()
{
    Asura_Random::s_xSeededGenerator.m_xGenerator.m_iLow = 0;
    Asura_Random::s_xSeededGenerator.m_xGenerator.m_iHigh = -1;
    Asura_Wii_Input::s_uMaxAllowedControllers = 2;
}

const char *Simp_Core::Platform_GetLevelExtension()
{
    return ".wii";
}

// Strap-screen language, readable as Menu.Wii.StrapLang.
const wchar_t *wszStrapLangName = L"Menu.Wii.StrapLang";
static unsigned int g_uStrapLanguage;

// The console language picks the game language. Only English, French and Spanish have strap screens.
// If there's no localised environment file for that language, the first language whose file exists
// is used.
Asura_LocalisedText_Language Simp_Core::Platform_GetLanguage()
{
    Asura_LocalisedText_Language eLanguage;
    switch (SCGetLanguage()) {
    case 3:  eLanguage = ASURA_LT_L_FRENCH; break;
    case 5:  eLanguage = ASURA_LT_L_ITALIAN; break;
    case 2:  eLanguage = ASURA_LT_L_GERMAN; break;
    case 4:  eLanguage = ASURA_LT_L_SPANISH; break;
    case 0:  eLanguage = ASURA_LT_L_JAPANESE; break;
    case 6:  eLanguage = ASURA_LT_L_DUTCH; break;
    default: eLanguage = ASURA_LT_L_ENGLISH; break;
    }

    g_uStrapLanguage = eLanguage;
    if (g_uStrapLanguage > ASURA_LT_L_FRENCH && g_uStrapLanguage != ASURA_LT_L_SPANISH) {
        g_uStrapLanguage = ASURA_LT_L_ENGLISH;
    }
    Asura_CommandConsole::AddVar(wszStrapLangName, &g_uStrapLanguage, 0, 0x7fffffff,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::MakeVarReadOnly(wszStrapLangName);

    bool bFound = false;
    char acFileName[32];
    Asura_PrintfToBfr(acFileName, "%s%sBE", 32, true, szLANGUAGE_PATH_PREFIX_TO_TEST_FOR,
                      Asura_LocalisedText::GetTwoCharCodeForLang(eLanguage));
    if (Asura_FileAccess::Platform_FileExists(acFileName)) {
        bFound = true;
    }
    if (!bFound) {
        for (unsigned int u = 0; u < ASURA_LT_L_NUM_LANGUAGES; u++) {
            char acTestFileName[32];
            Asura_PrintfToBfr(acTestFileName, "%s%sBE", 32, true, szLANGUAGE_PATH_PREFIX_TO_TEST_FOR,
                              Asura_LocalisedText::GetTwoCharCodeForLang((Asura_LocalisedText_Language)u));
            if (Asura_FileAccess::Platform_FileExists(acTestFileName)) {
                eLanguage = (Asura_LocalisedText_Language)u;
                break;
            }
        }
    }
    return eLanguage;
}
