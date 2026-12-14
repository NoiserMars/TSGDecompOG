#ifndef ASURA_COMMANDCONSOLE_H
#define ASURA_COMMANDCONSOLE_H

// Developer console: commands and variables, input / output buffers, display.

#include "Asura_CommandConsole_IO.h"

//-----------------------------------------------------------------------------
// Purpose: Static command console.
//-----------------------------------------------------------------------------
// Commands and variables are registered by name with when they get removed (shutdown or reset). The display is drawn
// by a command-console IO object.
class Asura_CommandConsole {
public:
    enum REMOVE { REMOVE_AT_SHUTDOWN, REMOVE_AT_RESET, REMOVE_DEFAULT = 1 };

    static bool AddCmd(const wchar_t *pwszName, bool (*pfnCmd)(bool), REMOVE eRemove, unsigned int uFlags);
    static bool AddCmd(const wchar_t *pwszName, bool (*pfnCmd)(bool, bool, bool), REMOVE eRemove,
                       unsigned int uFlags);
    static bool AddCmd(const wchar_t *pwszName, bool (*pfnCmd)(unsigned int, bool, bool), REMOVE eRemove,
                       unsigned int uFlags);
    static bool AddCmd(const wchar_t *pwszName, bool (*pfnCmd)(const char *, bool, bool), REMOVE eRemove,
                       unsigned int uFlags);
    static bool AddCmd(const wchar_t *pwszName, bool (*pfnCmd)(const wchar_t *, bool, bool), REMOVE eRemove,
                       unsigned int uFlags);
    static bool AddVar(const wchar_t *pwszName, bool *pbVar, REMOVE eRemove, unsigned int uFlags);
    static bool AddVar(const wchar_t *pwszName, int *piVar, int iMin, int iMax, REMOVE eRemove,
                       unsigned int uFlags);
    static bool AddVar(const wchar_t *pwszName, unsigned int *puVar, unsigned int uMin, unsigned int uMax,
                       REMOVE eRemove, unsigned int uFlags);
    static bool AddVar(const wchar_t *pwszName, float *pfVar, float fMin, float fMax, REMOVE eRemove,
                       unsigned int uFlags);
    static bool RemoveCmd(const wchar_t *wszCmd);
    static bool RemoveVar(const wchar_t *wszVar);
    static bool MakeVarReadOnly(const wchar_t *pwszName);
    static void EarlyInitialise();
    static void LateInitialise();
private:
    static void Platform_Initialise();
public:
    static bool IsConsoleDown();
private:
    static void KeyPressedCallback(ASURA_KEYID eKey);
public:
    static void Render();
    static void Reset();
    static void Shutdown();
    static void Update();
private:
    static void UpdateLineTimers();
public:
    static void Printf(const wchar_t *pwszFormat, ...);
    static void Printf(const char *pcFormat, ...);
private:
    static void SetBorderX(float fBorder);
    static void SetTexture(int iTexture);
    static void SetBackgroundColour(unsigned int uColour);
public:
    static void SetFontScale(float fScale);
    static void GetInputBfrInfo(const wchar_t **ppwszBuffer, unsigned int *puLength);
    static void GetOutputBfrInfo(const wchar_t *const **pppwszLines, unsigned int *puFirstLine, unsigned int *puNumLines);
    static bool Execute(const wchar_t *pwszCommand, bool *pbResult, void (*pfnOutput)(const wchar_t *));
private:
    static void DefaultExecuteOutputCallback(const wchar_t *wszOutput);
    static bool ConsoleCmd_SetBorder(float fBorder, bool bInterrogate, bool bHelp);
    static bool ConsoleCmd_SetFont(int iFont, bool bInterrogate, bool bHelp);
    static Asura_CommandConsole_IO *Project_CreateIO();
    static bool Project_OnConsoleUp();
    static bool Project_OnConsoleDown();
    static bool Project_IsConsoleToggled();
public:
    static bool Project_CheckRestrictions(unsigned int uFlags, bool bFlag);
};

#endif
