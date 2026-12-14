// GUI command console.
//  - console command: runs "<name> <args>" through the command console
//  - console variable: reads / writes a console variable by its name hash
//  - condition variable: compares a console variable against a value string
//  - manager: combines its condition variables with AND / OR / XOR (or is forced hidden)
// Getters and IsConditionMet look variables up by hash; the setters and GetStringBufferSize pass the name.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_CommandConsole.h"
#include "Asura_CommandConsole.h"
#include "Asura_CommandConsole_VarRepository.h"
#include "Asura_StringUtil.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Hash.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// True when the string has no buffer or is empty.
static inline bool IsStringBlank(const Asura_String &xString)
{
    return xString.Buffer ? xString.Buffer[0] == '\0' : true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Asura_GUIMenu_ConsoleCmd
// ---------------------------------------------------------------------------------------------------------------------

bool Asura_GUIMenu_ConsoleCmd::Execute(const char *szArgumentOverride, void (*pfnOutputCallback)(const wchar_t *)) const
{
    bool bReturn = false;
    if (m_xConsoleCmdName.LengthInCharacters) {
        wchar_t awcBuffer[256];
        const char *szArgs = szArgumentOverride ? szArgumentOverride : m_xConsoleCmdArgs.Buffer;

        if (!szArgs)
            szArgs = "";

        Asura_PrintfToBfr(awcBuffer, L"%S %S", 256, true, m_xConsoleCmdName.Buffer, szArgs);
        Asura_CommandConsole::Execute(awcBuffer, &bReturn, pfnOutputCallback);
    }

    return bReturn;
}

bool Asura_GUIMenu_ConsoleCmd::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    if (uVersion != 0) {
        return false;
    }

    xStream.ReadString(&m_xConsoleCmdName);
    xStream.ReadString(&m_xConsoleCmdArgs);
    return true;
}

void Asura_GUIMenu_ConsoleCmd::Copy(const Asura_GUIMenu_ConsoleCmd *pxCmd)
{
    m_xConsoleCmdName = pxCmd->m_xConsoleCmdName.Buffer;
    m_xConsoleCmdArgs = pxCmd->m_xConsoleCmdArgs.Buffer;
}

// ---------------------------------------------------------------------------------------------------------------------
// Asura_GUIMenu_ConsoleVar
// ---------------------------------------------------------------------------------------------------------------------

void Asura_GUIMenu_ConsoleVar::GetBoolValue(bool &bValue) const
{
    if (m_xConsoleVarName.LengthInCharacters) {
        bValue = Asura_CommandConsole_VarRepository::GetBoolValue(m_uConsoleVarNameHash);
    }
}

void Asura_GUIMenu_ConsoleVar::GetFloatValue(float &fValue) const
{
    if (m_xConsoleVarName.LengthInCharacters) {
        fValue = Asura_CommandConsole_VarRepository::GetFloatValue(m_uConsoleVarNameHash);
    }
}

void Asura_GUIMenu_ConsoleVar::GetIntValue(int &iValue) const
{
    if (m_xConsoleVarName.LengthInCharacters) {
        iValue = Asura_CommandConsole_VarRepository::GetIntValue(m_uConsoleVarNameHash);
    }
}

void Asura_GUIMenu_ConsoleVar::GetStringValue(wchar_t *wszValue, unsigned int uMaxLength) const
{
    if (m_xConsoleVarName.LengthInCharacters) {
        const wchar_t *wszCurVal;

        wszCurVal = Asura_CommandConsole_VarRepository::GetUnicodeStringValue(m_uConsoleVarNameHash);

        if (wszCurVal) {
            Asura_PrintfToBfr(wszValue, L"%s", uMaxLength + 1, true, wszCurVal);
        } else if (uMaxLength) {
            wszValue[0] = 0;
        }
    }
}

void Asura_GUIMenu_ConsoleVar::SetBoolValue(bool bValue) const
{
    if (m_xConsoleVarName.LengthInCharacters) {
        Asura_CommandConsole_VarRepository::SetBoolValue(m_xConsoleVarName.Buffer, bValue);
    }
}

void Asura_GUIMenu_ConsoleVar::SetFloatValue(float fValue) const
{
    if (m_xConsoleVarName.LengthInCharacters) {
        Asura_CommandConsole_VarRepository::SetFloatValue(m_xConsoleVarName.Buffer, fValue);
    }
}

void Asura_GUIMenu_ConsoleVar::SetIntValue(int iValue) const
{
    if (m_xConsoleVarName.LengthInCharacters) {
        Asura_CommandConsole_VarRepository::SetIntValue(m_xConsoleVarName.Buffer, iValue);
    }
}

void Asura_GUIMenu_ConsoleVar::SetStringValue(const wchar_t *wszValue) const
{
    if (m_xConsoleVarName.LengthInCharacters) {
        Asura_CommandConsole_VarRepository::SetUnicodeStringValue(m_xConsoleVarName.Buffer, wszValue);
    }
}

unsigned int Asura_GUIMenu_ConsoleVar::GetStringBufferSize() const
{
    if (m_xConsoleVarName.LengthInCharacters) {
        Asura_CommandConsole_VarRepository::Var *pxVar = Asura_CommandConsole_VarRepository::Find(m_xConsoleVarName.Buffer);
        if (pxVar && pxVar->m_eType == Asura_CommandConsole_VarRepository::Var::TYPE_STRING) {
            return pxVar->m_xData.uBfrSize;
        }
    }

    return 0;
}

bool Asura_GUIMenu_ConsoleVar::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    if (uVersion != 0) {
        return false;
    }

    xStream.ReadString(&m_xConsoleVarName);
    const char *szName = m_xConsoleVarName.Buffer;
    if (szName ? szName[0] == 0 : true)
        m_uConsoleVarNameHash = 0;
    else
        m_uConsoleVarNameHash = Asura_GetHashID(szName);
    return true;
}

bool Asura_GUIMenu_ConsoleVar::IsBlank() const
{
    if (IsStringBlank(m_xConsoleVarName))
        return true;

    return false;
}

void Asura_GUIMenu_ConsoleVar::Copy(const Asura_GUIMenu_ConsoleVar *pxVar)
{
    m_xConsoleVarName = pxVar->m_xConsoleVarName.Buffer;
    m_uConsoleVarNameHash = pxVar->m_uConsoleVarNameHash;
}

// ---------------------------------------------------------------------------------------------------------------------
// Asura_GUIMenu_ConditionVar
// ---------------------------------------------------------------------------------------------------------------------

Asura_GUIMenu_ConditionVar::Asura_GUIMenu_ConditionVar()
{
    m_eCondition = ASURA_GUIMENU_CONDITION_NONE;
    m_xVar.m_uConsoleVarNameHash = 0;
}

bool Asura_GUIMenu_ConditionVar::IsConditionMet() const
{
    if (IsStringBlank(m_xVar.m_xConsoleVarName))
        return true;

    Asura_CommandConsole_VarRepository::Var *pxVar;

    pxVar = Asura_CommandConsole_VarRepository::Find(m_xVar.m_uConsoleVarNameHash);
    if (!pxVar) {
        pxVar = Asura_CommandConsole_VarRepository::Find(m_xVar.m_uConsoleVarNameHash);
        if (!pxVar)
            return true;
    }

    switch (pxVar->m_eType) {
    case Asura_CommandConsole_VarRepository::Var::TYPE_BOOL: {
        bool bVar;
        m_xVar.GetBoolValue(bVar);

        bool bCompare;
        if (Asura_StringUtil::GetBoolValue(m_xValue.Buffer, &bCompare))
            return IsConditionMet(bVar, bCompare);
        break;
    }
    case Asura_CommandConsole_VarRepository::Var::TYPE_INT: {
        int iVar;
        m_xVar.GetIntValue(iVar);

        int iCompare;
        if (Asura_StringUtil::GetIntValue(m_xValue.Buffer, &iCompare, false))
            return IsConditionMet(iVar, iCompare);
        break;
    }
    case Asura_CommandConsole_VarRepository::Var::TYPE_FLOAT: {
        float fVar;
        m_xVar.GetFloatValue(fVar);

        float fCompare;
        if (Asura_StringUtil::GetFloatValue(m_xValue.Buffer, &fCompare))
            return IsConditionMet(fVar, fCompare);
        break;
    }
    }

    return true;
}

bool Asura_GUIMenu_ConditionVar::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    if (uVersion != 0) {
        return false;
    }

    if (m_xVar.ReadFromChunkStream(xStream)) {
        xStream.ReadString(&m_xValue);

        unsigned int uCondition;
        xStream >> uCondition;
        m_eCondition = (Asura_GUIMenu_Display_Condition)uCondition;
        return true;
    }

    return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Asura_GUIMenu_ConditionVarManager
// ---------------------------------------------------------------------------------------------------------------------

Asura_GUIMenu_ConditionVarManager::Asura_GUIMenu_ConditionVarManager()
{
    m_eOperator = ASURA_GUIMENU_LOGIC_AND;
    m_uNumConditionVars = 0;
    m_pxConditionVars = 0;
    m_bForcedHidden = false;
}

Asura_GUIMenu_ConditionVarManager::~Asura_GUIMenu_ConditionVarManager()
{
    delete[] m_pxConditionVars;
}

bool Asura_GUIMenu_ConditionVarManager::IsConditionMet() const
{
    if (m_bForcedHidden) {
        return false;
    }

    if (m_uNumConditionVars == 0) {
        return true;
    }

    bool bResult = true;

    switch (m_eOperator) {
    case ASURA_GUIMENU_LOGIC_AND:
        for (unsigned int i = 0; i < m_uNumConditionVars; ++i) {
            if (!m_pxConditionVars[i].IsConditionMet()) {
                bResult = false;
                break;
            }
        }
        break;

    case ASURA_GUIMENU_LOGIC_OR:
        bResult = false;
        for (unsigned int i = 0; i < m_uNumConditionVars; ++i) {
            if (m_pxConditionVars[i].IsConditionMet()) {
                bResult = true;
                break;
            }
        }
        break;

    case ASURA_GUIMENU_LOGIC_XOR:
        bResult = false;
        for (unsigned int i = 0; i < m_uNumConditionVars; ++i) {
            if (!IsStringBlank(m_pxConditionVars[i].m_xVar.m_xConsoleVarName)) {
                if (m_pxConditionVars[i].IsConditionMet())
                    bResult = !bResult;
            }
        }
        break;
    }

    return bResult;
}

void Asura_GUIMenu_ConditionVarManager::Copy(const Asura_GUIMenu_ConditionVarManager *pxManager)
{
    m_eOperator = pxManager->m_eOperator;
    m_uNumConditionVars = pxManager->m_uNumConditionVars;

    delete[] m_pxConditionVars;
    m_pxConditionVars = m_uNumConditionVars ? new Asura_GUIMenu_ConditionVar[m_uNumConditionVars] : 0;

    for (unsigned int i = 0; i < m_uNumConditionVars; ++i) {
        m_pxConditionVars[i].Copy(&pxManager->m_pxConditionVars[i]);
    }
}

bool Asura_GUIMenu_ConditionVarManager::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    if (uVersion != 0) {
        return false;
    }

    unsigned int uOperator;
    xStream >> uOperator;
    m_eOperator = (Asura_GUIMenu_LogicalOperator)uOperator;
    xStream >> m_uNumConditionVars;
    if (m_uNumConditionVars)
        m_pxConditionVars = new Asura_GUIMenu_ConditionVar[m_uNumConditionVars];

    for (unsigned int i = 0; i < m_uNumConditionVars; ++i) {
        if (!m_pxConditionVars[i].ReadFromChunkStream(xStream)) {
            return false;
        }
    }

    return true;
}
