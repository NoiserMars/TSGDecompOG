// GUI on-screen keyboard. A GUI page (hash 0x685963fa, loaded from GUIMenu\OSK.guiBE if absent) driven by three console
// commands its buttons send. Typed characters build an internal buffer, shown by the page's text element (hash
// 0x01be3ee8); Shutdown copies the buffer back to the caller's. Commands within five frames of the last accepted one
// are ignored.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_OnScreenKeyboard.h"
#include "Asura_GUIMenu_System.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_CommandConsole.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_Timers.h"
#include "Asura_Mem.h"
#include "MSL_string.h"
#include "MSL_wstring.h"

#include "Asura_String.h"   // Asura_PrintfToBfr

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_GUIMenu_OnScreenKeyboard::s_bOSKSetup;
bool Asura_GUIMenu_OnScreenKeyboard::s_bUpperCaseOSK;
bool Asura_GUIMenu_OnScreenKeyboard::s_bEnableEnd;
char *Asura_GUIMenu_OnScreenKeyboard::s_pcOSKFilename;
int Asura_GUIMenu_OnScreenKeyboard::s_eExitType;
unsigned int Asura_GUIMenu_OnScreenKeyboard::s_uLastFocusedMenu;
wchar_t *Asura_GUIMenu_OnScreenKeyboard::s_pwszInternalTextBuffer;
unsigned int Asura_GUIMenu_OnScreenKeyboard::s_uNumInternalTextBufferChars;
wchar_t *Asura_GUIMenu_OnScreenKeyboard::s_pwszOutputTextBuffer;
unsigned int Asura_GUIMenu_OnScreenKeyboard::s_uCursorPos;
unsigned int Asura_GUIMenu_OnScreenKeyboard::s_uTextInputFrameNumber;

static inline void FreeOSKFilename()
{
    if (Asura_GUIMenu_OnScreenKeyboard::s_pcOSKFilename)
    {
        free(Asura_GUIMenu_OnScreenKeyboard::s_pcOSKFilename);
        Asura_GUIMenu_OnScreenKeyboard::s_pcOSKFilename = 0;
    }
}

static inline void SetOSKFilename(const char *pcFilename)
{
    if (pcFilename)
    {
        FreeOSKFilename();
        unsigned int uLength = strlen(pcFilename) + 1;
        Asura_GUIMenu_OnScreenKeyboard::s_pcOSKFilename = (char *)malloc(uLength * sizeof(wchar_t) - uLength);
        strcpy(Asura_GUIMenu_OnScreenKeyboard::s_pcOSKFilename, pcFilename);
    }
}

// Shows the internal buffer in the keyboard page's text element.
static inline void RefreshTextElement()
{
    Asura_GUIMenu_Menu_Page *pxPage = Asura_GUIMenu_System::FindMenuPageByID(0x685963fa);    // "On_Screen_Keyboard"
    if (pxPage)
    {
        Asura_GUIMenu_Root *pxText = pxPage->FindContainerObject(0x01be3ee8);
        if (pxText->GetType() == Asura_GUIMenu_Root::ASURA_GUIMENU_TYPEID_ELEMENT_TEXT)
            ((Asura_GUIMenu_Element_Text *)pxText)->SetText(Asura_GUIMenu_OnScreenKeyboard::s_pwszInternalTextBuffer);
    }
}

void Asura_GUIMenu_OnScreenKeyboard::Initialise(wchar_t *pwszBuffer, unsigned int uMaxChars)
{
    if (s_bOSKSetup)
        return;
    if (!pwszBuffer)
        return;
    if (!uMaxChars)
        return;
    s_bOSKSetup = false;
    s_bUpperCaseOSK = false;
    s_pcOSKFilename = 0;
    s_eExitType = 0;
    s_uLastFocusedMenu = 0;
    s_pwszInternalTextBuffer = 0;
    s_uNumInternalTextBufferChars = 0;
    s_uCursorPos = 0;
    s_pwszOutputTextBuffer = 0;

    Asura_CommandConsole::AddCmd(L"Menu.OSK.ButtonClick", ConsoleCmd_OSKButtonClick, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.OSK.DeleteChar", ConsoleCmd_OSKDeleteChar, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddCmd(L"Menu.OSK.ToggleCase", ConsoleCmd_OSKToggleCase, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.OSK.UpperCaseMode", &s_bUpperCaseOSK, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole::AddVar(L"Menu.OSK.EnableEnd", &s_bEnableEnd, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);

    SetOSKFilename("GUIMenu\\OSK.guiBE");
    s_bOSKSetup = true;

    if (!Asura_GUIMenu_System::DoesMenuPageExist(0x685963fa))    // "On_Screen_Keyboard"
    {
        char acFileName[256];
        Asura_PrintfToBfr(acFileName, "GUIMenu\\OSK.guiBE", 0xffffffff, true);
        Asura_ChunkLoading_System::LoadAsuraFile(acFileName);
    }

    s_pwszOutputTextBuffer = pwszBuffer;
    s_pwszInternalTextBuffer = (wchar_t *)malloc((uMaxChars + 1) * sizeof(wchar_t));
    memset(s_pwszInternalTextBuffer, 0, uMaxChars * sizeof(wchar_t));
    if (s_pwszOutputTextBuffer && s_pwszOutputTextBuffer[0])
        wcsncpy(s_pwszInternalTextBuffer, s_pwszOutputTextBuffer, uMaxChars + 1);
    UpdateEnableEnd();
    s_uNumInternalTextBufferChars = uMaxChars;
    RefreshTextElement();

    s_uLastFocusedMenu = Asura_GUIMenu_System::GetFocusedMenuByID();
    Asura_GUIMenu_System::OpenMenuPage(0x685963fa, true, false);    // "On_Screen_Keyboard"
    Asura_GUIMenu_Menu_Page *pxPage = Asura_GUIMenu_System::GetMenuPageByID(0x685963fa);    // "On_Screen_Keyboard"
    if (pxPage)
        pxPage->Update(0.05f);
    s_uTextInputFrameNumber = Asura_Timers::s_uFrameNumber;
}

void Asura_GUIMenu_OnScreenKeyboard::Update()
{
    if (Asura_GUIMenu_System::IsMenuPageHashActive(0x685963fa))    // "On_Screen_Keyboard"
    {
        UpdateEnableEnd();
        Platform_Update();
    }
}

void Asura_GUIMenu_OnScreenKeyboard::UpdateEnableEnd()
{
    if (!s_pwszInternalTextBuffer)
    {
        s_bEnableEnd = false;
        s_uCursorPos = 0;
        return;
    }

    // Leading spaces are dropped.
    wchar_t *pwszSource = s_pwszInternalTextBuffer;
    wchar_t *pwszDestination = pwszSource;
    while (*pwszSource == ' ')
        pwszSource++;
    while (*pwszSource)
    {
        *pwszDestination = *pwszSource;
        pwszDestination++;
        pwszSource++;
    }
    *pwszDestination = 0;

    s_bEnableEnd = s_pwszInternalTextBuffer[0] != 0;
    s_uCursorPos = wcslen(s_pwszInternalTextBuffer);
}

void Asura_GUIMenu_OnScreenKeyboard::Shutdown()
{
    if (s_bOSKSetup == true)
    {
        Asura_GUIMenu_System::CloseMenuPage(0x685963fa);    // "On_Screen_Keyboard"
        Asura_GUIMenu_System::DestroyMenuPage(0x685963fa, false);    // "On_Screen_Keyboard"
        if (Asura_GUIMenu_System::IsMenuPageHashActive(s_uLastFocusedMenu))
            Asura_GUIMenu_System::SetFocusedMenuByID(s_uLastFocusedMenu);
        s_uLastFocusedMenu = 0;

        Asura_CommandConsole::RemoveCmd(L"Menu.OSK.ButtonClick");
        Asura_CommandConsole::RemoveCmd(L"Menu.OSK.DeleteChar");
        Asura_CommandConsole::RemoveCmd(L"Menu.OSK.ToggleCase");
        Asura_CommandConsole::RemoveVar(L"Menu.OSK.UpperCaseMode");
        Asura_CommandConsole::RemoveVar(L"Menu.OSK.EnableEnd");

        FreeOSKFilename();

        if (s_pwszOutputTextBuffer && s_pwszInternalTextBuffer)
            wcsncpy(s_pwszOutputTextBuffer, s_pwszInternalTextBuffer, s_uNumInternalTextBufferChars + 1);
        s_pwszOutputTextBuffer = 0;
        if (s_pwszInternalTextBuffer)
        {
            free(s_pwszInternalTextBuffer);
            s_pwszInternalTextBuffer = 0;
            s_uNumInternalTextBufferChars = 0;
        }
        s_bOSKSetup = false;
    }
}

int Asura_GUIMenu_OnScreenKeyboard::GetExitType()
{
    return s_eExitType;
}

bool Asura_GUIMenu_OnScreenKeyboard::ConsoleCmd_OSKButtonClick(const wchar_t *pwszParam, bool bHelp, bool bBriefHelp)
{
    if (bBriefHelp)
    {
        Asura_CommandConsole::Printf(L"Menu.OSK.ButtonClick");
        Asura_CommandConsole::Printf(L"    Notifies about a OSK button click.");
    }
    else if (bHelp)
    {
        Asura_CommandConsole::Printf(L"Menu.OSK.ButtonClick");
        Asura_CommandConsole::Printf(L"    Notifies about a OSK button click.");
        Asura_CommandConsole::Printf(L"    value passed is the 1 or 2 characters.");
        Asura_CommandConsole::Printf(L"    the two chars are the characters for lower then upper case.");
        Asura_CommandConsole::Printf(L"    If only 1 char exists it will use that regardless.");
        Asura_CommandConsole::Printf(L"    END = close menu.");
        Asura_CommandConsole::Printf(L"    SPACE = Space character.");
    }
    else
    {
        if (Asura_Timers::s_uFrameNumber <= s_uTextInputFrameNumber + 5)
            return true;
        s_uTextInputFrameNumber = Asura_Timers::s_uFrameNumber;

        if (pwszParam)
        {
            if (wcscmp(pwszParam, L"END") == 0 && s_bEnableEnd)
            {
                // Trailing spaces are dropped.
                if (s_pwszInternalTextBuffer)
                {
                    int iLength = wcslen(s_pwszInternalTextBuffer);
                    while (iLength > 0 && s_pwszInternalTextBuffer[iLength - 1] == ' ')
                    {
                        iLength--;
                        s_pwszInternalTextBuffer[iLength] = 0;
                    }
                }
                s_eExitType = 2;
                return true;
            }

            wchar_t wcCharacter;
            if (wcscmp(pwszParam, L"SPACE") == 0)
            {
                wcCharacter = L' ';
            }
            else
            {
                bool bHasBothCases = wcslen(pwszParam) > 1;
                bool bUpperCase = s_bUpperCaseOSK;
                if (bHasBothCases == true)
                    wcCharacter = pwszParam[bUpperCase];
                else
                    wcCharacter = pwszParam[0];
            }

            wchar_t *pwszBuffer = s_pwszInternalTextBuffer;
            if (pwszBuffer && wcslen(pwszBuffer) < s_uNumInternalTextBufferChars)
            {
                wchar_t awcCharacter[16];
                awcCharacter[0] = wcCharacter;
                awcCharacter[1] = 0;
                wcscat(pwszBuffer, awcCharacter);
                UpdateEnableEnd();
                RefreshTextElement();
            }
        }
    }
    return true;
}

bool Asura_GUIMenu_OnScreenKeyboard::ConsoleCmd_OSKDeleteChar(bool bHelp)
{
    if (bHelp)
    {
        Asura_CommandConsole::Printf(L"Menu.OSK.DeleteChar");
        Asura_CommandConsole::Printf(L"    Does the equivalent of a backspace (deletes a character).");
    }
    else
    {
        if (Asura_Timers::s_uFrameNumber <= s_uTextInputFrameNumber + 5)
            return true;
        s_uTextInputFrameNumber = Asura_Timers::s_uFrameNumber;

        wchar_t *pwszBuffer = s_pwszInternalTextBuffer;
        if (pwszBuffer)
        {
            int iLength = wcslen(pwszBuffer);
            if (iLength > 0)
            {
                pwszBuffer[iLength - 1] = 0;
                UpdateEnableEnd();
                RefreshTextElement();
            }
        }
    }
    return true;
}

bool Asura_GUIMenu_OnScreenKeyboard::ConsoleCmd_OSKToggleCase(bool bHelp)
{
    if (bHelp)
    {
        Asura_CommandConsole::Printf(L"Menu.OSK.ToggleCase");
        Asura_CommandConsole::Printf(L"    Toggles between upper/lower case.");
    }
    else
    {
        if (Asura_Timers::s_uFrameNumber <= s_uTextInputFrameNumber + 5)
            return true;
        s_uTextInputFrameNumber = Asura_Timers::s_uFrameNumber;
        s_bUpperCaseOSK ^= true;
    }
    return true;
}
