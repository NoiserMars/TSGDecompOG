#ifndef ASURA_GUIMENU_ONSCREENKEYBOARD_H
#define ASURA_GUIMENU_ONSCREENKEYBOARD_H

// On-screen keyboard: text entry for menus, driven by its console commands.
// Static. Edits an internal text buffer (button clicks, delete, case toggle) and copies it to the output buffer. Exit
// type says how it closed (1 cancelled, 2 accepted).
class Asura_GUIMenu_OnScreenKeyboard {
public:
    static void Initialise(wchar_t *pwszBuffer, unsigned int uMaxChars);
    static void Update();
    static void UpdateEnableEnd();
    static void Shutdown();
    static int GetExitType();
    static bool ConsoleCmd_OSKButtonClick(const wchar_t *pwszParam, bool bHelp, bool bBriefHelp);
    static bool ConsoleCmd_OSKDeleteChar(bool bHelp);
    static bool ConsoleCmd_OSKToggleCase(bool bHelp);
    static void Platform_Update();   // in Asura_Platform_GUIMenu_OnScreenKeyboard.cpp

    static bool s_bOSKSetup;
    static bool s_bUpperCaseOSK;
    static bool s_bEnableEnd;
    static char *s_pcOSKFilename;
    static int s_eExitType;
    static unsigned int s_uLastFocusedMenu;
    static wchar_t *s_pwszInternalTextBuffer;
    static unsigned int s_uNumInternalTextBufferChars;
    static wchar_t *s_pwszOutputTextBuffer;
    static unsigned int s_uCursorPos;
    static unsigned int s_uTextInputFrameNumber;
};

#endif
