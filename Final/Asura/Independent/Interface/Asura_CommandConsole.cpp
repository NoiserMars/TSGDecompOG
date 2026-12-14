// Command console. Commands and variables are registered by name in two sorted lists, with hash trees for look-up.
// Typed text is split into command + parameter and either executed as a command or used to read / set a variable.
// Output goes into a ring of 64 lines (unless the IO object archives it) and is shown by the IO object. Built-ins:
// clear, help, list commands / variables, and set font scale, border, font and time scale.
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_CommandConsole.h"
#include "Asura_CommandConsole_CmdList.h"
#include "Asura_CommandConsole_VarRepository.h"
#include "Asura_CommandConsole_IO.h"
#include "Asura_ClientEntity_ConsoleVar.h"
#include "Asura_TemplateHashTree.h"
#include "Asura_StringUtil.h"
#include "Asura_String.h"
#include "Asura_Hash.h"
#include "Asura_Timers.h"
#include "MSL_stdarg.h"
#include "MSL_wstring.h"
#include "MSL_ctype.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

extern "C" {
int wcsicmp(const wchar_t *pwszA, const wchar_t *pwszB) __attribute__((nothrow));
int wcsnicmp(const wchar_t *pwszA, const wchar_t *pwszB, unsigned long uCount) __attribute__((nothrow));
int wcsncmp(const wchar_t *pwszA, const wchar_t *pwszB, unsigned long uCount) __attribute__((nothrow));
}

// The va_list forms of the formatted print.
unsigned int Asura_PrintfToBfr(char *szBfr, const char *szFormat, va_list xArgs, unsigned int uMaxChars,
                               bool bForceNul);
unsigned int Asura_PrintfToBfr(wchar_t *wszBfr, const wchar_t *wszFormat, va_list xArgs, unsigned int uMaxChars,
                               bool bForceNul);

static bool g_bConsoleDown;
static bool g_bConsoleEnabled;
static void (*g_pfnOutputOverride)(const wchar_t *);
Asura_CommandConsole_IO *g_pxIO;
static wchar_t **g_pwszConsoleContents;
static unsigned int g_uConsoleNumLinesUsed;
static unsigned int g_uConsoleFirstLineUsed;
static unsigned int g_uConsoleLastLineUsed;
static wchar_t g_wszConsoleInputBuffer[128];
static unsigned int g_uConsoleInputCursorPosition;
static wchar_t g_wszTabCompletionBuffer[128];
static wchar_t g_awszConsoleInputHistory[8][128];
static unsigned int g_uConsoleNumInputHistoryLines;
static unsigned int g_uConsoleFirstInputHistoryLine;
static int g_iConsoleCurInputHistoryEntry;
static float g_afLineTimers[14];
static unsigned int g_uNumTimedLines;

Asura_CommandConsole_CmdList::Node *Asura_CommandConsole_CmdList::s_pxRoot;
Asura_TemplateHashTree<Asura_CommandConsole_CmdList::Node *> Asura_CommandConsole_CmdList::s_xNodeTree;
Asura_CommandConsole_VarRepository::Var *Asura_CommandConsole_VarRepository::s_pxRoot;
Asura_TemplateHashTree<Asura_CommandConsole_VarRepository::Var *> Asura_CommandConsole_VarRepository::s_xVarTree;

static bool ConsoleCmd_Clear(bool bHelp);
static bool ConsoleCmd_Help(const wchar_t *wszCommand, bool bInterrogate, bool bHelp);
static bool ConsoleCmd_ListCmds(const wchar_t *wszPrefix, bool bInterrogate, bool bHelp);
static bool ConsoleCmd_ListVars(const wchar_t *wszPrefix, bool bInterrogate, bool bHelp);
static bool ConsoleCmd_FontScale(float fScale, bool bInterrogate, bool bHelp);
static bool ConsoleCmd_Timescale(float fScale, bool bInterrogate, bool bHelp);
static bool ParseCommandBuffer(const wchar_t *wszCommand, bool bEcho, bool bAddToHistory, bool *pbResult,
                               void (*pfnOutput)(const wchar_t *));
static void UpdateOutputBufferStateForNewLine();

// A name's hash is the hash of its narrow form.
static inline unsigned int GetNameHash(const wchar_t *wszName)
{
    char szName[128];
    Asura_PrintfToBfr(szName, "%S", 128, true, wszName);
    return Asura_GetHashID(szName);
}

bool Asura_CommandConsole::AddCmd(const wchar_t *pwszName, bool (*pfnCmd)(bool), REMOVE eRemove, unsigned int uFlags)
{
    Asura_CommandConsole_CmdList::CmdFn xCmdFn;
    xCmdFn.pfnVoid = pfnCmd;
    return Asura_CommandConsole_CmdList::Add(pwszName, Asura_CommandConsole_CmdList::CMDTYPE_VOID, xCmdFn, eRemove,
                                             uFlags);
}

bool Asura_CommandConsole::AddCmd(const wchar_t *pwszName, bool (*pfnCmd)(bool, bool, bool), REMOVE eRemove,
                                  unsigned int uFlags)
{
    Asura_CommandConsole_CmdList::CmdFn xCmdFn;
    xCmdFn.pfnBool = pfnCmd;
    return Asura_CommandConsole_CmdList::Add(pwszName, Asura_CommandConsole_CmdList::CMDTYPE_BOOL, xCmdFn, eRemove,
                                             uFlags);
}

bool Asura_CommandConsole::AddCmd(const wchar_t *pwszName, bool (*pfnCmd)(unsigned int, bool, bool), REMOVE eRemove,
                                  unsigned int uFlags)
{
    Asura_CommandConsole_CmdList::CmdFn xCmdFn;
    xCmdFn.pfnUint = pfnCmd;
    return Asura_CommandConsole_CmdList::Add(pwszName, Asura_CommandConsole_CmdList::CMDTYPE_UINT, xCmdFn, eRemove,
                                             uFlags);
}

bool Asura_CommandConsole::AddCmd(const wchar_t *pwszName, bool (*pfnCmd)(const char *, bool, bool), REMOVE eRemove,
                                  unsigned int uFlags)
{
    Asura_CommandConsole_CmdList::CmdFn xCmdFn;
    xCmdFn.pfnString = pfnCmd;
    return Asura_CommandConsole_CmdList::Add(pwszName, Asura_CommandConsole_CmdList::CMDTYPE_STRING, xCmdFn, eRemove,
                                             uFlags);
}

bool Asura_CommandConsole::AddCmd(const wchar_t *pwszName, bool (*pfnCmd)(const wchar_t *, bool, bool),
                                  REMOVE eRemove, unsigned int uFlags)
{
    Asura_CommandConsole_CmdList::CmdFn xCmdFn;
    xCmdFn.pfnWString = pfnCmd;
    return Asura_CommandConsole_CmdList::Add(pwszName, Asura_CommandConsole_CmdList::CMDTYPE_WSTRING, xCmdFn,
                                             eRemove, uFlags);
}

bool Asura_CommandConsole::RemoveCmd(const wchar_t *wszCmd)
{
    return Asura_CommandConsole_CmdList::Remove(wszCmd);
}

bool Asura_CommandConsole::AddVar(const wchar_t *pwszName, bool *pbVar, REMOVE eRemove, unsigned int uFlags)
{
    Asura_CommandConsole_VarRepository::Var::Data xData;
    xData.pbData = pbVar;
    xData.uRestrictions = uFlags;
    return Asura_CommandConsole_VarRepository::Add(pwszName, Asura_CommandConsole_VarRepository::Var::TYPE_BOOL, xData,
                                                   eRemove, false);
}

bool Asura_CommandConsole::AddVar(const wchar_t *pwszName, int *piVar, int iMin, int iMax, REMOVE eRemove,
                                  unsigned int uFlags)
{
    Asura_CommandConsole_VarRepository::Var::Data xData;
    xData.piData = piVar;
    xData.iLowerLimit = iMin;
    xData.iUpperLimit = iMax;
    xData.uRestrictions = uFlags;
    return Asura_CommandConsole_VarRepository::Add(pwszName, Asura_CommandConsole_VarRepository::Var::TYPE_INT, xData,
                                                   eRemove, false);
}

bool Asura_CommandConsole::AddVar(const wchar_t *pwszName, unsigned int *puVar, unsigned int uMin, unsigned int uMax,
                                  REMOVE eRemove, unsigned int uFlags)
{
    Asura_CommandConsole_VarRepository::Var::Data xData;
    xData.piData = (int *)puVar;
    xData.iLowerLimit = uMin;
    xData.iUpperLimit = uMax;
    xData.uRestrictions = uFlags;
    return Asura_CommandConsole_VarRepository::Add(pwszName, Asura_CommandConsole_VarRepository::Var::TYPE_INT, xData,
                                                   eRemove, false);
}

bool Asura_CommandConsole::AddVar(const wchar_t *pwszName, float *pfVar, float fMin, float fMax, REMOVE eRemove,
                                  unsigned int uFlags)
{
    Asura_CommandConsole_VarRepository::Var::Data xData;
    xData.pfData = pfVar;
    xData.fLowerLimit = fMin;
    xData.fUpperLimit = fMax;
    xData.uRestrictions = uFlags;
    return Asura_CommandConsole_VarRepository::Add(pwszName, Asura_CommandConsole_VarRepository::Var::TYPE_FLOAT,
                                                   xData, eRemove, false);
}

bool Asura_CommandConsole::RemoveVar(const wchar_t *wszVar)
{
    return Asura_CommandConsole_VarRepository::Remove(wszVar, false);
}

bool Asura_CommandConsole::MakeVarReadOnly(const wchar_t *pwszName)
{
    return Asura_CommandConsole_VarRepository::MakeVarReadOnly(pwszName);
}

// Creates the IO object and output ring, clears the input, registers the built-in commands.
void Asura_CommandConsole::EarlyInitialise()
{
    g_pxIO = Project_CreateIO();
    g_bConsoleDown = !g_pxIO->CanBeHidden();
    g_bConsoleEnabled = true;
    g_pfnOutputOverride = 0;
    if (!g_pxIO->CanArchiveOutput()) {
        g_pwszConsoleContents = new wchar_t *[64];
        g_pwszConsoleContents[0] = new wchar_t[64 * 128];
        for (unsigned int u = 1; u < 64; u++)
            g_pwszConsoleContents[u] = g_pwszConsoleContents[0] + u * 128;
        g_uConsoleNumLinesUsed = 0;
    }
    g_wszConsoleInputBuffer[0] = 0;
    g_uConsoleInputCursorPosition = 0;
    g_wszTabCompletionBuffer[0] = 0;
    g_uConsoleNumInputHistoryLines = 0;
    g_iConsoleCurInputHistoryEntry = -1;
    Asura_CommandConsole_CmdList::Initialise();
    Asura_CommandConsole_VarRepository::Initialise();

    Asura_CommandConsole_CmdList::CmdFn xClear;
    xClear.pfnVoid = ConsoleCmd_Clear;
    Asura_CommandConsole_CmdList::Add(L"Clear", Asura_CommandConsole_CmdList::CMDTYPE_VOID, xClear, REMOVE_AT_SHUTDOWN,
                                      0);
    Asura_CommandConsole_CmdList::CmdFn xHelp;
    xHelp.pfnWString = ConsoleCmd_Help;
    Asura_CommandConsole_CmdList::Add(L"Help", Asura_CommandConsole_CmdList::CMDTYPE_WSTRING, xHelp,
                                      REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole_CmdList::CmdFn xQuestion;
    xQuestion.pfnWString = ConsoleCmd_Help;
    Asura_CommandConsole_CmdList::Add(L"?", Asura_CommandConsole_CmdList::CMDTYPE_WSTRING, xQuestion,
                                      REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole_CmdList::CmdFn xListCmds;
    xListCmds.pfnWString = ConsoleCmd_ListCmds;
    Asura_CommandConsole_CmdList::Add(L"ListCmds", Asura_CommandConsole_CmdList::CMDTYPE_WSTRING, xListCmds,
                                      REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole_CmdList::CmdFn xListVars;
    xListVars.pfnWString = ConsoleCmd_ListVars;
    Asura_CommandConsole_CmdList::Add(L"ListVars", Asura_CommandConsole_CmdList::CMDTYPE_WSTRING, xListVars,
                                      REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole_CmdList::CmdFn xFontScale;
    xFontScale.pfnFloat = ConsoleCmd_FontScale;
    Asura_CommandConsole_CmdList::Add(L"FontScale", Asura_CommandConsole_CmdList::CMDTYPE_FLOAT, xFontScale,
                                      REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole_CmdList::CmdFn xTextBorder;
    xTextBorder.pfnFloat = ConsoleCmd_SetBorder;
    Asura_CommandConsole_CmdList::Add(L"TextBorder", Asura_CommandConsole_CmdList::CMDTYPE_FLOAT, xTextBorder,
                                      REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole_CmdList::CmdFn xSetFont;
    xSetFont.pfnInt = ConsoleCmd_SetFont;
    Asura_CommandConsole_CmdList::Add(L"SetFont", Asura_CommandConsole_CmdList::CMDTYPE_INT, xSetFont,
                                      REMOVE_AT_SHUTDOWN, 0);
    Asura_CommandConsole_CmdList::CmdFn xTimeScale;
    xTimeScale.pfnFloat = ConsoleCmd_Timescale;
    Asura_CommandConsole_CmdList::Add(L"TimeScale", Asura_CommandConsole_CmdList::CMDTYPE_FLOAT, xTimeScale,
                                      REMOVE_AT_SHUTDOWN, 0);
    Platform_Initialise();
}

bool Asura_CommandConsole::IsConsoleDown()
{
    return g_bConsoleDown;
}

void Asura_CommandConsole::KeyPressedCallback(ASURA_KEYID eKey)
{
}

void Asura_CommandConsole::Render()
{
    g_pxIO->Render();
}

// Removes the variables and commands that only last until a reset, and resets the IO object.
void Asura_CommandConsole::Reset()
{
    Asura_CommandConsole_VarRepository::Reset();
    Asura_CommandConsole_CmdList::Reset();
    g_pxIO->Reset();
    g_bConsoleDown = !g_pxIO->CanBeHidden();
    g_bConsoleEnabled = true;
    g_pfnOutputOverride = 0;
}

void Asura_CommandConsole::Shutdown()
{
    Asura_CommandConsole_VarRepository::Shutdown();
    Asura_CommandConsole_CmdList::Shutdown();
    if (g_pwszConsoleContents) {
        delete[] g_pwszConsoleContents[0];
        delete[] g_pwszConsoleContents;
        g_pwszConsoleContents = 0;
    }
    delete g_pxIO;
    g_pxIO = 0;
}

// Takes input while the console is down; raises / lowers the console when the project toggles it.
#pragma dont_inline on
void Asura_CommandConsole::Update()
{
    if (g_bConsoleDown) {
        if (g_pxIO->CanSupplyInput()) {
            g_pxIO->GetInput(KeyPressedCallback);
        } else if (Project_IsConsoleToggled() && g_pxIO->CanBeHidden() && Project_OnConsoleUp()) {
            g_bConsoleDown = false;
            g_pxIO->SetDown(false, false);
            g_wszConsoleInputBuffer[0] = 0;
            g_uConsoleInputCursorPosition = 0;
            g_wszTabCompletionBuffer[0] = 0;
            g_iConsoleCurInputHistoryEntry = -1;
        }
    } else if (g_bConsoleEnabled && Project_IsConsoleToggled() && Project_OnConsoleDown()) {
        g_bConsoleDown = true;
        g_pxIO->SetDown(true, false);
        g_uNumTimedLines = 0;
    }
    UpdateLineTimers();
    g_pxIO->Update();
}
#pragma dont_inline reset

// Prints one line to the console (or to the output override set for the command being executed).
void Asura_CommandConsole::Printf(const wchar_t *pwszFormat, ...)
{
    wchar_t wszBfr[128];
    va_list xArgs;
    va_start(xArgs, pwszFormat);
    Asura_PrintfToBfr(wszBfr, pwszFormat, xArgs, 128, true);
    va_end(xArgs);
    Asura_StringUtil::StripWhitespace(wszBfr, 2);
    void (*pfnOverride)(const wchar_t *) = g_pfnOutputOverride;
    void (*pfnOutput)(const wchar_t *) = DefaultExecuteOutputCallback;
    bool bOverride = g_pfnOutputOverride != 0;
    if (g_pfnOutputOverride) {
        g_pfnOutputOverride = 0;
        pfnOutput = pfnOverride;
    }
    pfnOutput(wszBfr);
    if (bOverride)
        g_pfnOutputOverride = pfnOutput;
    g_pxIO->Scroll(true, true);
}

void Asura_CommandConsole::Printf(const char *pcFormat, ...)
{
    char szBfr[128];
    va_list xArgs;
    va_start(xArgs, pcFormat);
    Asura_PrintfToBfr(szBfr, pcFormat, xArgs, 128, true);
    va_end(xArgs);
    Printf(L"%S", szBfr);
}

void Asura_CommandConsole::SetBorderX(float fBorder)
{
    g_pxIO->SetBorderX(fBorder);
}

void Asura_CommandConsole::SetTexture(int iTexture)
{
    g_pxIO->SetTexture(iTexture);
}

void Asura_CommandConsole::SetBackgroundColour(unsigned int uColour)
{
    g_pxIO->SetBackgroundColour(uColour);
}

bool Asura_CommandConsole::ConsoleCmd_SetBorder(float fBorder, bool bInterrogate, bool bHelp)
{
    if (bHelp) {
        Printf(L"changes the horizontal border. value must be between 0.0 and 10.0");
    } else if (bInterrogate) {
        Printf(L"cur border is %.1f.", g_pxIO->GetBorderX());
    } else {
        if (fBorder >= 0.0f && fBorder <= 10.0f) {
            g_pxIO->SetBorderX(fBorder);
        } else {
            Printf(L"value must be between 0.0 and 10.0");
            return false;
        }
    }
    return true;
}

bool Asura_CommandConsole::ConsoleCmd_SetFont(int iFont, bool bInterrogate, bool bHelp)
{
    if (bHelp || bInterrogate)
        Printf(L"sets font handle. out-of-range values will cause default font to be used");
    else
        return g_pxIO->SetFont(iFont);
    return true;
}

void Asura_CommandConsole::SetFontScale(float fScale)
{
    g_pxIO->SetTextScale(fScale);
}

void Asura_CommandConsole::GetInputBfrInfo(const wchar_t **ppwszBuffer, unsigned int *puLength)
{
    if (ppwszBuffer)
        *ppwszBuffer = g_wszConsoleInputBuffer;
    if (puLength)
        *puLength = g_uConsoleInputCursorPosition;
}

void Asura_CommandConsole::GetOutputBfrInfo(const wchar_t *const **pppwszLines, unsigned int *puFirstLine,
                                            unsigned int *puNumLines)
{
    if (pppwszLines)
        *pppwszLines = g_pwszConsoleContents;
    if (puFirstLine)
        *puFirstLine = g_uConsoleFirstLineUsed;
    if (puNumLines)
        *puNumLines = g_uConsoleNumLinesUsed;
}

bool Asura_CommandConsole::Execute(const wchar_t *pwszCommand, bool *pbResult, void (*pfnOutput)(const wchar_t *))
{
    return ParseCommandBuffer(pwszCommand, false, false, pbResult, pfnOutput);
}

// Output goes to the IO object's archive, or is split into lines of the output ring.
#pragma dont_inline on
void Asura_CommandConsole::DefaultExecuteOutputCallback(const wchar_t *wszOutput)
{
    if (g_pxIO->CanArchiveOutput()) {
        g_pxIO->AddOutput(wszOutput);
        return;
    }
    do {
        wchar_t *wszSplitPoint = g_pxIO->GetLineSplitPoint(wszOutput);
        unsigned int uLength = wszSplitPoint - wszOutput + 1;
        if (uLength > 128)
            uLength = 128;
        UpdateOutputBufferStateForNewLine();
        Asura_PrintfToBfr(g_pwszConsoleContents[g_uConsoleLastLineUsed], L"%s", uLength, true, wszOutput);
        wszOutput = wszSplitPoint;
    } while (wszOutput && *wszOutput);
}
#pragma dont_inline reset

// Adds a command unless a command or variable already uses the name. List kept sorted by name.
bool Asura_CommandConsole_CmdList::Add(const wchar_t *wszCmdName, CMDTYPE eType, const CmdFn &xCmdFn,
                                       Asura_CommandConsole::REMOVE eRemove, unsigned int uRestrictions)
{
    if (!wszCmdName || !*wszCmdName || !xCmdFn.pfnVoid)
        return false;
    if (Find(wszCmdName, false))
        return false;
    if (Asura_CommandConsole_VarRepository::Find(wszCmdName))
        return false;
    Node *pxNode = new Node;
    if (!pxNode)
        return false;
    pxNode->wszName = (wchar_t *)wszCmdName;
    pxNode->eType = eType;
    pxNode->xCmdFn = xCmdFn;
    pxNode->eRemove = eRemove;
    pxNode->uRestrictions = uRestrictions;
    Node *pxPrev = 0;
    Node *pxCur;
    for (pxCur = s_pxRoot; pxCur && wcsicmp(pxNode->wszName, pxCur->wszName) > 0; pxCur = pxCur->pxNext)
        pxPrev = pxCur;
    if (pxPrev)
        pxPrev->pxNext = pxNode;
    else
        s_pxRoot = pxNode;
    pxNode->pxNext = pxCur;
    char szName[128];
    Asura_PrintfToBfr(szName, "%S", 128, true, wszCmdName);
    *s_xNodeTree.AddNode(Asura_GetHashID(szName)) = pxNode;
    return true;
}

bool Asura_CommandConsole_CmdList::Remove(const wchar_t *wszName)
{
    if (!wszName || !*wszName)
        return false;
    Node *pxNode;
    for (pxNode = s_pxRoot; pxNode && wcsicmp(pxNode->wszName, wszName); pxNode = pxNode->pxNext)
        ;
    if (!pxNode)
        return false;
    Node *pxPrev;
    for (pxPrev = s_pxRoot; pxPrev && pxPrev->pxNext != pxNode; pxPrev = pxPrev->pxNext)
        ;
    if (!pxPrev)
        return false;
    pxPrev->pxNext = pxNode->pxNext;
    delete pxNode;
    s_xNodeTree.DeleteNodeByHash(GetNameHash(wszName));
    return true;
}

// Converts the parameter text to the command's type and calls the command; an empty parameter asks for its current
// value.
bool Asura_CommandConsole_CmdList::Exec(const wchar_t *wszCmdName, const wchar_t *wszParameter, bool bHelpReq, bool *pbReturnValue)
{
    const Node *pxCmdNode = Find(wszCmdName, false);
    if (!pxCmdNode)
        return false;
    bool bResult;
    if (pxCmdNode->uRestrictions && !Asura_CommandConsole::Project_CheckRestrictions(pxCmdNode->uRestrictions, true)) {
        bResult = false;
    } else {
        switch (pxCmdNode->eType) {
        case CMDTYPE_VOID:
            bResult = pxCmdNode->xCmdFn.pfnVoid(bHelpReq);
            break;
        case CMDTYPE_BOOL: {
            bool bValue = false;
            if (!*wszParameter || Asura_StringUtil::GetBoolValue(wszParameter, &bValue)) {
                bResult = pxCmdNode->xCmdFn.pfnBool(bValue, *wszParameter == 0, bHelpReq);
            } else {
                Asura_CommandConsole::Printf(L"%s: ERROR: Invalid parameter.", pxCmdNode->wszName);
                bResult = false;
            }
            break;
        }
        case CMDTYPE_INT:
        case CMDTYPE_UINT: {
            int iParamValue = 0;
            if (!*wszParameter || Asura_StringUtil::GetIntValue(wszParameter, &iParamValue, false)) {
                if (pxCmdNode->eType == CMDTYPE_UINT) {
                    if (*wszParameter && iParamValue < 0) {
                        Asura_CommandConsole::Printf(L"%s: ERROR: Parameter cannot be negative.", pxCmdNode->wszName);
                        bResult = false;
                    } else {
                        bResult = pxCmdNode->xCmdFn.pfnUint(iParamValue, *wszParameter == 0, bHelpReq);
                    }
                } else {
                    bResult = pxCmdNode->xCmdFn.pfnInt(iParamValue, *wszParameter == 0, bHelpReq);
                }
            } else {
                Asura_CommandConsole::Printf(L"%s: ERROR: Invalid parameter.", pxCmdNode->wszName);
                bResult = false;
            }
            break;
        }
        case CMDTYPE_FLOAT: {
            float fParamValue = 0.0f;
            if (!*wszParameter || Asura_StringUtil::GetFloatValue(wszParameter, &fParamValue)) {
                bResult = pxCmdNode->xCmdFn.pfnFloat(fParamValue, *wszParameter == 0, bHelpReq);
            } else {
                Asura_CommandConsole::Printf(L"%s: ERROR: Invalid parameter.", pxCmdNode->wszName);
                bResult = false;
            }
            break;
        }
        case CMDTYPE_STRING: {
            char szParam[128];
            Asura_PrintfToBfr(szParam, "%S", 128, true, wszParameter);
            bResult = pxCmdNode->xCmdFn.pfnString(szParam, *wszParameter == 0, bHelpReq);
            break;
        }
        case CMDTYPE_WSTRING:
            bResult = pxCmdNode->xCmdFn.pfnWString(wszParameter, *wszParameter == 0, bHelpReq);
            break;
        default:
            bResult = false;
            break;
        }
    }
    if (pbReturnValue)
        *pbReturnValue = bResult;
    return true;
}

// Finds a command by name; on a partial match, searches the sorted list for the first command the name starts.
const Asura_CommandConsole_CmdList::Node *Asura_CommandConsole_CmdList::Find(const wchar_t *wszCmdName,
                                                                            bool bAcceptPrefixMatches)
{
    if (bAcceptPrefixMatches) {
        const Node *pxFound = 0;
        if (wszCmdName && *wszCmdName) {
            int iLength = wcslen(wszCmdName);
            for (const Node *pxNode = s_pxRoot; pxNode; pxNode = pxNode->pxNext) {
                int iCompare;
                if (bAcceptPrefixMatches)
                    iCompare = wcsnicmp(wszCmdName, pxNode->wszName, iLength);
                else
                    iCompare = wcsicmp(wszCmdName, pxNode->wszName);
                if (iCompare <= 0) {
                    if (iCompare == 0)
                        pxFound = pxNode;
                    break;
                }
            }
        }
        return pxFound;
    }
    if (wszCmdName && *wszCmdName) {
        Node **ppxNode = s_xNodeTree.GetDataByHash(GetNameHash(wszCmdName), true);
        if (ppxNode)
            return *ppxNode;
    }
    return 0;
}

// Removes the commands that only last until a reset.
void Asura_CommandConsole_CmdList::Reset()
{
    Node *pxPrev = 0;
    for (Node *pxCur = s_pxRoot; pxCur;) {
        Node *pxNext = pxCur->pxNext;
        if (pxCur->eRemove == Asura_CommandConsole::REMOVE_AT_RESET) {
            if (pxPrev)
                pxPrev->pxNext = pxNext;
            else if (pxCur == s_pxRoot)
                s_pxRoot = pxNext;
            char szCmdName[128];
            Asura_PrintfToBfr(szCmdName, "%S", 128, true, pxCur->wszName);
            s_xNodeTree.DeleteNodeByHash(Asura_GetHashID(szCmdName));
            delete pxCur;
        } else {
            pxPrev = pxCur;
        }
        pxCur = pxNext;
    }
}

inline void Asura_CommandConsole_CmdList::Initialise()
{
    s_pxRoot = 0;
}

inline void Asura_CommandConsole_CmdList::Shutdown()
{
    s_xNodeTree.Reset();
    Node *pxNode = s_pxRoot;
    while (pxNode) {
        Node *pxNext = pxNode->pxNext;
        delete pxNode;
        pxNode = pxNext;
    }
    s_pxRoot = 0;
}

// A new variable takes its place in the list, which is kept sorted by name.
Asura_CommandConsole_VarRepository::Var::Var(wchar_t *wszName, const char *szDesc, bool bReadOnly, bool *pbModified,
                                             TYPE eType, Asura_CommandConsole::REMOVE eRemove, Data xData)
    : m_wszName(wszName), m_szDesc((char *)szDesc), m_bReadOnly(bReadOnly), m_pbModified(pbModified), m_eType(eType),
      m_eRemove(eRemove), m_xData(xData)
{
    Var *pxPrev = 0;
    Var *pxNext;
    for (pxNext = s_pxRoot; pxNext && wcsicmp(m_wszName, pxNext->m_wszName) > 0; pxNext = pxNext->m_pxNext)
        pxPrev = pxNext;
    if (pxPrev)
        pxPrev->m_pxNext = this;
    else
        s_pxRoot = this;
    m_pxNext = pxNext;
}

// Adds a variable unless the name is already used. If a console-variable entity already registered it, the variable
// takes the code's value instead.
bool Asura_CommandConsole_VarRepository::Add(const wchar_t *wszVarName, Var::TYPE eType, const Var::Data &xData,
                                             Asura_CommandConsole::REMOVE eRemove, bool bConsoleVarEntity)
{
    if (!wszVarName || !*wszVarName || !xData.uPtrVal)
        return false;
    wchar_t *wszName = Asura_StringUtil::Duplicate(wszVarName);
    if (!wszName)
        return false;
    if (Find(wszName)) {
        if (!bConsoleVarEntity &&
            Asura_ClientEntity_ConsoleVar::TransferConsoleVarToCode(wszVarName, eType, xData, eRemove)) {
            delete[] wszName;
            return true;
        }
        delete[] wszName;
        return false;
    }
    if (Asura_CommandConsole_CmdList::Find(wszName, false)) {
        delete[] wszName;
        return false;
    }
    Var *pxVar = new Var(wszName, 0, false, 0, eType, eRemove, xData);
    if (!pxVar)
        return false;
    char szName[128];
    Asura_PrintfToBfr(szName, "%S", 128, true, wszName);
    *s_xVarTree.AddNode(Asura_GetHashID(szName)) = pxVar;
    return true;
}

inline void Asura_CommandConsole_VarRepository::UnlinkVar(Var &xVar)
{
    if (s_pxRoot == &xVar) {
        s_pxRoot = xVar.m_pxNext;
    } else {
        Var *pxVar = s_pxRoot;
        while (pxVar->m_pxNext != &xVar)
            pxVar = pxVar->m_pxNext;
        pxVar->m_pxNext = xVar.m_pxNext;
    }
}

inline Asura_CommandConsole_VarRepository::Var::~Var()
{
    delete[] m_wszName;
    delete[] (char *)m_szDesc;
    UnlinkVar(*this);
}

inline Asura_CommandConsole_VarRepository::Var *Asura_CommandConsole_VarRepository::Find(const wchar_t *wszName)
{
    if (wszName && *wszName) {
        Var **ppxVar = s_xVarTree.GetDataByHash(GetNameHash(wszName), true);
        if (ppxVar)
            return *ppxVar;
    }
    return 0;
}

inline bool Asura_CommandConsole_VarRepository::Remove(const wchar_t *wszVarName, const bool bRemoveChildren)
{
    if (!wszVarName || !*wszVarName)
        return false;
    Var *pxVar = s_pxRoot;
    while (pxVar && wcsicmp(pxVar->m_wszName, wszVarName))
        pxVar = pxVar->m_pxNext;
    if (!pxVar)
        return false;
    s_xVarTree.DeleteNodeByHash(GetNameHash(wszVarName));
    delete pxVar;
    return true;
}

inline bool Asura_CommandConsole_VarRepository::MakeVarReadOnly(const wchar_t *wszVarName)
{
    Var *pxVar = Find(wszVarName);
    if (pxVar) {
        pxVar->m_bReadOnly = true;
        return true;
    }
    return false;
}

inline void Asura_CommandConsole_VarRepository::Initialise()
{
    s_pxRoot = 0;
}

inline void Asura_CommandConsole_VarRepository::Reset()
{
    Var *pxVar = s_pxRoot;
    while (pxVar) {
        Var *pxNext = pxVar->m_pxNext;
        if (pxVar->m_eRemove == Asura_CommandConsole::REMOVE_AT_RESET) {
            s_xVarTree.DeleteNodeByHash(GetNameHash(pxVar->m_wszName));
            delete pxVar;
        }
        pxVar = pxNext;
    }
}

Asura_CommandConsole_VarRepository::Var *Asura_CommandConsole_VarRepository::Find(const char *szName)
{
    wchar_t wszName[128];
    Asura_PrintfToBfr(wszName, L"%S", 128, true, szName);
    return Find(wszName);
}

Asura_CommandConsole_VarRepository::Var *Asura_CommandConsole_VarRepository::Find(const unsigned int uHash)
{
    if (uHash) {
        Var **ppxVar = s_xVarTree.GetDataByHash(uHash, true);
        if (ppxVar)
            return *ppxVar;
    }
    return 0;
}

bool Asura_CommandConsole_VarRepository::GetBoolValue(const unsigned int uHash)
{
    Var *pxVar = Find(uHash);
    if (!pxVar)
        return false;
    if (pxVar->m_eType == Var::TYPE_BOOL)
        return *pxVar->m_xData.pbData;
    return false;
}

int Asura_CommandConsole_VarRepository::GetIntValue(const unsigned int uHash)
{
    Var *pxVar = Find(uHash);
    if (!pxVar)
        return 0;
    if (pxVar->m_eType == Var::TYPE_INT)
        return *pxVar->m_xData.piData;
    return 0;
}

float Asura_CommandConsole_VarRepository::GetFloatValue(const unsigned int uHash)
{
    Var *pxVar = Find(uHash);
    if (!pxVar)
        return 0.0f;
    if (pxVar->m_eType == Var::TYPE_FLOAT)
        return *pxVar->m_xData.pfData;
    return 0.0f;
}

const wchar_t *Asura_CommandConsole_VarRepository::GetUnicodeStringValue(const unsigned int uHash)
{
    Var *pxVar = Find(uHash);
    if (!pxVar)
        return 0;
    if (pxVar->m_eType == Var::TYPE_STRING)
        return pxVar->m_xData.wszData;
    return 0;
}

bool Asura_CommandConsole_VarRepository::SetBoolValue(const char *szVarName, bool bValue)
{
    wchar_t wszValue[16];
    Asura_PrintfToBfr(wszValue, L"%d", 16, true, bValue);
    bool bSetOK = false;
    wchar_t wszVarName[128];
    Asura_PrintfToBfr(wszVarName, L"%S", 128, true, szVarName);
    SetValue(wszVarName, wszValue, &bSetOK);
    return bSetOK;
}

bool Asura_CommandConsole_VarRepository::SetIntValue(const char *szVarName, int iValue)
{
    wchar_t wszValue[16];
    Asura_PrintfToBfr(wszValue, L"%d", 16, true, iValue);
    bool bSetOK = false;
    wchar_t wszVarName[128];
    Asura_PrintfToBfr(wszVarName, L"%S", 128, true, szVarName);
    SetValue(wszVarName, wszValue, &bSetOK);
    return bSetOK;
}

bool Asura_CommandConsole_VarRepository::SetFloatValue(const char *szVarName, float fValue)
{
    wchar_t wszValue[16];
    Asura_PrintfToBfr(wszValue, L"%f", 16, true, fValue);
    bool bSetOK = false;
    wchar_t wszVarName[128];
    Asura_PrintfToBfr(wszVarName, L"%S", 128, true, szVarName);
    SetValue(wszVarName, wszValue, &bSetOK);
    return bSetOK;
}

bool Asura_CommandConsole_VarRepository::SetUnicodeStringValue(const char *szVarName, const wchar_t *wszValue)
{
    bool bSetOK = false;
    wchar_t wszVarName[128];
    Asura_PrintfToBfr(wszVarName, L"%S", 128, true, szVarName);
    SetValue(wszVarName, wszValue, &bSetOK);
    return bSetOK;
}

bool Asura_CommandConsole_VarRepository::ReportValue(const wchar_t *wszVarName)
{
    Var *pxVar = Find(wszVarName);
    if (!pxVar)
        return false;
    switch (pxVar->m_eType) {
    case Var::TYPE_BOOL:
        Asura_CommandConsole::Printf(L"%s: %s", pxVar->m_wszName, *pxVar->m_xData.pbData ? L"true" : L"false");
        break;
    case Var::TYPE_FLOAT:
        Asura_CommandConsole::Printf(L"%s: %.6f", pxVar->m_wszName, *pxVar->m_xData.pfData);
        break;
    case Var::TYPE_INT:
        Asura_CommandConsole::Printf(L"%s: %i", pxVar->m_wszName, *pxVar->m_xData.piData);
        break;
    case Var::TYPE_STRING:
        Asura_CommandConsole::Printf(L"%s: %s", pxVar->m_wszName, pxVar->m_xData.wszData);
        break;
    }
    return true;
}

// Widens a float for a variable-argument call.
static inline double AsDouble(float f) { return f; }
bool Asura_CommandConsole_VarRepository::ReportRange(const wchar_t *wszVarName)
{
    Var *pxVar = Find(wszVarName);
    if (!pxVar)
        return false;
    switch (pxVar->m_eType) {
    case Var::TYPE_BOOL:
        Asura_CommandConsole::Printf(L"Allowed range of %s: true or false (can also use 0 or 1)", pxVar->m_wszName);
        break;
    case Var::TYPE_FLOAT:
        Asura_CommandConsole::Printf(L"Allowed range of %s: [%.1f,%.1f]", pxVar->m_wszName, AsDouble(pxVar->m_xData.fLowerLimit),
                                     AsDouble(pxVar->m_xData.fUpperLimit));
        break;
    case Var::TYPE_INT:
        Asura_CommandConsole::Printf(L"Allowed range of %s: [%i,%i]", pxVar->m_wszName, pxVar->m_xData.iLowerLimit,
                                     pxVar->m_xData.iUpperLimit);
        break;
    case Var::TYPE_STRING:
        Asura_CommandConsole::Printf(L"Allowed length of %s: %d characters", pxVar->m_wszName,
                                     pxVar->m_xData.uBfrSize - 1);
        break;
    }
    return true;
}

inline bool Asura_CommandConsole_VarRepository::IsVarReadOnly(const wchar_t *wszVarName)
{
    Var *pxVar = Find(wszVarName);
    return pxVar ? pxVar->m_bReadOnly : false;
}

// Sets a variable from text, checking type and range; an unusable value is reported with the range.
bool Asura_CommandConsole_VarRepository::SetValue(const wchar_t *wszVarName, const wchar_t *wszValue, bool *pbSetOK)
{
    Var *pxVar = Find(wszVarName);
    if (!pxVar)
        return false;
    if (pxVar->m_bReadOnly)
        return false;
    bool bError = false;
    bool bOutOfRange = false;
    bool bModified = false;
    if (pxVar->m_xData.uRestrictions)
        bError = !Asura_CommandConsole::Project_CheckRestrictions(pxVar->m_xData.uRestrictions, false);
    if (!bError) {
        const wchar_t *wszType = 0;
        const wchar_t *wszReason = L"invalid";
        switch (pxVar->m_eType) {
        case Var::TYPE_BOOL: {
            wszType = L"boolean";
            bool bValue;
            if (!Asura_StringUtil::GetBoolValue(wszValue, &bValue)) {
                bError = true;
            } else if (*pxVar->m_xData.pbData != bValue) {
                *pxVar->m_xData.pbData = bValue;
                bModified = true;
            }
            break;
        }
        case Var::TYPE_FLOAT: {
            wszType = L"floating point";
            bError = true;
            float fValue;
            if (Asura_StringUtil::GetFloatValue(wszValue, &fValue)) {
                if (pxVar->m_xData.fLowerLimit <= fValue && fValue <= pxVar->m_xData.fUpperLimit) {
                    if (*pxVar->m_xData.pfData != fValue) {
                        *pxVar->m_xData.pfData = fValue;
                        bModified = true;
                    }
                    bError = false;
                } else {
                    wszReason = L"outside permitted range";
                    bOutOfRange = true;
                }
            }
            break;
        }
        case Var::TYPE_INT: {
            wszType = L"integer";
            bError = true;
            int iValue;
            if (Asura_StringUtil::GetIntValue(wszValue, &iValue, false)) {
                if (pxVar->m_xData.iLowerLimit <= iValue && iValue <= pxVar->m_xData.iUpperLimit) {
                    if (*pxVar->m_xData.piData != iValue) {
                        *pxVar->m_xData.piData = iValue;
                        bModified = true;
                    }
                    bError = false;
                } else {
                    wszReason = L"outside permitted range";
                    bOutOfRange = true;
                }
            }
            break;
        }
        case Var::TYPE_STRING: {
            unsigned int uStrippedLength = wcslen(wszValue);
            const wchar_t *wszString = Asura_StringUtil::StripQuotes(wszValue, &uStrippedLength);
            unsigned int uLength = uStrippedLength;
            if (uLength + 1 > pxVar->m_xData.uBfrSize) {
                uLength = uStrippedLength = pxVar->m_xData.uBfrSize - 1;
                wszType = L"string";
                wszReason = L"too long";
                bError = true;
                bOutOfRange = true;
            }
            bModified = wcsncmp(pxVar->m_xData.wszData, wszString, uLength) != 0;
            wcsncpy(pxVar->m_xData.wszData, wszString, uLength);
            pxVar->m_xData.wszData[uStrippedLength] = 0;
            break;
        }
        case Var::TYPE_INVALID:
            wszType = L"Var::Invalid";
            wszReason = L"Trying to set data to an invalid Var Type.";
            bError = true;
            break;
        }
        if (bError) {
            if (pxVar->m_eType == Var::TYPE_STRING)
                Asura_CommandConsole::Printf(L"Truncated setting of %s variable '%s' because value specified was %s.",
                                             wszType, wszVarName, wszReason);
            else
                Asura_CommandConsole::Printf(L"Could not set %s variable '%s' because value specified was %s.", wszType,
                                             wszVarName, wszReason);
            if (bOutOfRange)
                ReportRange(wszVarName);
        }
        if (bModified && pxVar->m_pbModified)
            *pxVar->m_pbModified = true;
    }
    if (pbSetOK)
        *pbSetOK = !bError;
    return true;
}

inline void Asura_CommandConsole_VarRepository::Shutdown()
{
    s_xVarTree.Reset();
    while (s_pxRoot)
        delete s_pxRoot;
}

static bool ConsoleCmd_Clear(bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"Clear");
        Asura_CommandConsole::Printf(L"    Clears the console.");
    } else if (g_pxIO->CanArchiveOutput()) {
        g_pxIO->ClearOutput();
    } else {
        g_uConsoleNumLinesUsed = 0;
    }
    return true;
}

// Describes the console, runs a command's help, or shows a variable's description and range.
static bool ConsoleCmd_Help(const wchar_t *wszCommand, bool bInterrogate, bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"Help");
        Asura_CommandConsole::Printf(L"    Describes how to use the console.");
    } else if (bInterrogate) {
        Asura_CommandConsole::Printf(L"How to use the console:");
        Asura_CommandConsole::Printf(L"");
        Asura_CommandConsole::Printf(L"    Type 'listcmds' for a list of all available commands.");
        Asura_CommandConsole::Printf(L"    Type 'listcmds <prefix>' for a list of commands beginning with <prefix>.");
        Asura_CommandConsole::Printf(L"    Type 'help <command>' or '? <command>' for help with a specific command.");
        Asura_CommandConsole::Printf(L"    Type '<command> [<parameter>]' to execute a command.");
        Asura_CommandConsole::Printf(L"");
        Asura_CommandConsole::Printf(L"    Type 'listvars' for a list of all available variables.");
        Asura_CommandConsole::Printf(L"    Type 'listvars <prefix>' for a list of variables beginning with <prefix>.");
        Asura_CommandConsole::Printf(L"    Type '<var name>' to view the value of a variable.");
        Asura_CommandConsole::Printf(L"    Type '<var name> <value>' to set the value of a variable.");
    } else if (!Asura_CommandConsole_CmdList::Exec(wszCommand, L"", true, 0)) {
        Asura_CommandConsole_VarRepository::Var *pxVar = Asura_CommandConsole_VarRepository::Find(wszCommand);
        if (pxVar) {
            if (pxVar->m_szDesc)
                Asura_CommandConsole::Printf(pxVar->m_szDesc);
            else
                Asura_CommandConsole::Printf("no help available for var %S", wszCommand);
            if (pxVar->m_bReadOnly)
                Asura_CommandConsole::Printf("var is read-only");
            else
                Asura_CommandConsole_VarRepository::ReportRange(wszCommand);
        } else {
            Asura_CommandConsole::Printf(L"Command '%s' not found.", wszCommand);
            return false;
        }
    }
    return true;
}

static bool ConsoleCmd_ListCmds(const wchar_t *wszPrefix, bool bInterrogate, bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"ListCmds [<prefix>]");
        Asura_CommandConsole::Printf(L"    Lists all available console commands. If the prefix");
        Asura_CommandConsole::Printf(L"    parameter is specified then only commands beginning");
        Asura_CommandConsole::Printf(L"    with that string are listed.");
    } else {
        const Asura_CommandConsole_CmdList::Node *pxNode = Asura_CommandConsole_CmdList::GetRootNode();
        if (pxNode) {
            int iLength = wcslen(wszPrefix);
            bool bFoundAny = false;
            Asura_CommandConsole::Printf(L"Available console commands:");
            while (pxNode) {
                if (!iLength || !wcsnicmp(pxNode->wszName, wszPrefix, iLength)) {
                    Asura_CommandConsole::Printf(L"    %s", pxNode->wszName);
                    bFoundAny = true;
                }
                pxNode = pxNode->pxNext;
            }
            if (!bFoundAny)
                Asura_CommandConsole::Printf(L"    [none found matching specified prefix]");
        } else {
            Asura_CommandConsole::Printf(L"No commands available.");
        }
    }
    return true;
}

static bool ConsoleCmd_ListVars(const wchar_t *wszPrefix, bool bInterrogate, bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"ListVars [<prefix>]");
        Asura_CommandConsole::Printf(L"    Lists all available variables. If the prefix");
        Asura_CommandConsole::Printf(L"    parameter is specified then only variables beginning");
        Asura_CommandConsole::Printf(L"    with that string are listed.");
    } else {
        const Asura_CommandConsole_VarRepository::Var *pxVar = Asura_CommandConsole_VarRepository::GetRootNode();
        if (pxVar) {
            int iLength = wcslen(wszPrefix);
            bool bFoundAny = false;
            Asura_CommandConsole::Printf(L"Available variables:");
            while (pxVar) {
                if (!iLength || !wcsnicmp(pxVar->m_wszName, wszPrefix, iLength)) {
                    Asura_CommandConsole::Printf(L"    %s", pxVar->m_wszName);
                    bFoundAny = true;
                }
                pxVar = pxVar->m_pxNext;
            }
            if (!bFoundAny)
                Asura_CommandConsole::Printf(L"    [none found matching specified prefix]");
        } else {
            Asura_CommandConsole::Printf(L"No variables available.");
        }
    }
    return true;
}

static bool ConsoleCmd_FontScale(float fScale, bool bInterrogate, bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"FontScale <float size>");
        Asura_CommandConsole::Printf(L"    changes the console font scale. Must be between %.1f and %.1f.", 0.2999999f,
                                     2.0f);
    } else if (bInterrogate) {
        Asura_CommandConsole::Printf(L"    current font scale is %.1f.", g_pxIO->GetTextScale());
    } else {
        if (fScale >= 0.2999999f && fScale <= 2.0f) {
            g_pxIO->SetTextScale(fScale);
        } else {
            Asura_CommandConsole::Printf(L"value must be between %.1f and %.1f.", 0.2999999f, 2.0f);
            return false;
        }
    }
    return true;
}

static bool ConsoleCmd_Timescale(float fScale, bool bInterrogate, bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"TimeScale: sets game time scale");
    } else if (bInterrogate) {
        float fTimeScale = Asura_Timers::GetGameTimeScale();
        Asura_CommandConsole::Printf(L"Timescale = %.2f", fTimeScale);
    } else {
        if (fScale < 0.0f)
            fScale = 0.0f;
        if (fScale > 3.0f)
            fScale = 3.0f;
        Asura_Timers::SetGameTimeScale(fScale);
        Asura_CommandConsole::Printf(L"Timescale set to %.2f", fScale);
    }
    return true;
}

// Splits a line into command + parameter, runs the command or reads / sets the variable; optionally keeps the line in
// the input history.
static bool ParseCommandBuffer(const wchar_t *wszCmdBfr, bool bEcho, bool bInputFromConsole, bool *pbReturnValue,
                               void (*pfnOutputCallback)(const wchar_t *))
{
    while (*wszCmdBfr == L' ' || *wszCmdBfr == L'\t')
        wszCmdBfr++;
    wchar_t wcFirst = *wszCmdBfr;
    int ilen = wcslen(wszCmdBfr);
    if (ilen < 1)
        return false;
    if (ilen > 2 && wcFirst == L'\\' && wszCmdBfr[1] == L'\\')
        return false;
    if (ilen >= 128)
        return false;
    g_pfnOutputOverride = pfnOutputCallback;
    if (bEcho)
        Asura_CommandConsole::Printf(L"> %s", wszCmdBfr);

    wchar_t wszCommandName[128];
    wchar_t wszParameter[128];
    {
        int eParseState = 0;
        wchar_t *wszCmdOut = wszCommandName;
        wchar_t *wszParamOut = wszParameter;
        for (unsigned int u = 0; u < 127 && wszCmdBfr[u]; u++) {
            wchar_t wcChar = wszCmdBfr[u];
        switch (eParseState) {
        case 0:
            if (!iswspace(wcChar)) {
                *wszCmdOut++ = wcChar;
                eParseState = 1;
            }
            break;
        case 1:
            if (iswspace(wcChar))
                eParseState = 2;
            else
                *wszCmdOut++ = wcChar;
            break;
        case 2:
            if (!iswspace(wcChar)) {
                *wszParamOut++ = wcChar;
                eParseState = 3;
            }
            break;
        case 3:
            *wszParamOut++ = wcChar;
            break;
        }
        }
        *wszCmdOut = 0;
        *wszParamOut = 0;
    }

    bool bValid;
    if (wszCommandName[0]) {
        Asura_StringUtil::StripWhitespace(wszParameter, 3);
        bValid = Asura_CommandConsole_CmdList::Exec(wszCommandName, wszParameter, false, pbReturnValue);
        if (!bValid) {
            if (wszParameter[0]) {
                if (Asura_CommandConsole_VarRepository::IsVarReadOnly(wszCommandName)) {
                    bValid = true;
                    Asura_CommandConsole::Printf(L"Variable '%s' is read-only.", wszCommandName);
                } else {
                    bValid = Asura_CommandConsole_VarRepository::SetValue(wszCommandName, wszParameter, pbReturnValue);
                }
            } else {
                bValid = Asura_CommandConsole_VarRepository::ReportValue(wszCommandName);
                if (pbReturnValue)
                    *pbReturnValue = bValid;
            }
        }
        if (!bValid)
            Asura_CommandConsole::Printf(L"Invalid command or variable '%s'.", wszCommandName);
        if (bInputFromConsole) {
            if (g_uConsoleNumInputHistoryLines) {
                g_uConsoleFirstInputHistoryLine = g_uConsoleFirstInputHistoryLine ? g_uConsoleFirstInputHistoryLine - 1 : 7;
                if (g_uConsoleNumInputHistoryLines < 8)
                    g_uConsoleNumInputHistoryLines++;
            } else {
                g_uConsoleNumInputHistoryLines = 1;
                g_uConsoleFirstInputHistoryLine = 0;
            }
            wcscpy(g_awszConsoleInputHistory[g_uConsoleFirstInputHistoryLine], g_wszConsoleInputBuffer);
            g_iConsoleCurInputHistoryEntry = -1;
            g_wszConsoleInputBuffer[0] = 0;
            g_uConsoleInputCursorPosition = 0;
            g_wszTabCompletionBuffer[0] = 0;
        }
    } else {
        Asura_CommandConsole::Printf(L"Syntax error: command \"%ls\" found.", wszCmdBfr);
        bValid = false;
    }
    g_pfnOutputOverride = 0;
    return bValid;
}

// Moves the output ring on by one line.
static void UpdateOutputBufferStateForNewLine()
{
    if (!g_uConsoleNumLinesUsed) {
        g_uConsoleNumLinesUsed = 1;
        g_uConsoleFirstLineUsed = 0;
        g_uConsoleLastLineUsed = 0;
    } else if (g_uConsoleNumLinesUsed == 64) {
        if (++g_uConsoleFirstLineUsed == 64)
            g_uConsoleFirstLineUsed = 0;
        if (++g_uConsoleLastLineUsed == 64)
            g_uConsoleLastLineUsed = 0;
    } else {
        g_uConsoleNumLinesUsed++;
        if (++g_uConsoleLastLineUsed == 64)
            g_uConsoleLastLineUsed = 0;
    }
}

// Counts down the timed lines shown while the console is up; shows fewer as they run out.
void Asura_CommandConsole::UpdateLineTimers()
{
    unsigned int uOldNumTimedLines = g_uNumTimedLines;
    if (g_uNumTimedLines) {
        float fTime = Asura_Timers::GetFrameTime();
        for (unsigned int u = 0; u < g_uNumTimedLines; u++) {
            g_afLineTimers[u] -= fTime;
            if (g_afLineTimers[u] <= 0.0f) {
                g_uNumTimedLines--;
                g_afLineTimers[u] = g_afLineTimers[g_uNumTimedLines];
                u--;
            }
        }
        if (uOldNumTimedLines != g_uNumTimedLines)
            g_pxIO->SetPartiallyDown(g_uNumTimedLines, false);
    }
}

void Asura_CommandConsole::LateInitialise()
{
}
