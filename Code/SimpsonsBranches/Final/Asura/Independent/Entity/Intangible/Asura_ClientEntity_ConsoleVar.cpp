// Client console-variable entity. Names a console variable (name and hash) and owns it when no code variable does:
// adds it to the repository with its own storage (GetDefaultData), passes it to another entity of the same name when
// destroyed, and applies the server's change messages (set, add, multiply, toggle; clamped to the limits).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_ConsoleVar.h"
#include "Asura_Entity_Server.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_String.h"
#include "Asura_Hash.h"
#include "Asura_RoundToInt.h"
#include "Asura_Entity_Classification.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ClientEntity_ConsoleVar>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ClientEntity_ConsoleVar> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ClientEntity_ConsoleVar>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

typedef Asura_CommandConsole_VarRepository::Var ConsoleVar;

inline ConsoleVar::TYPE Asura_ClientEntity_ConsoleVar::ConvertType(TYPE eType)
{
    switch (eType) {
    case TYPE_BOOL:
        return ConsoleVar::TYPE_BOOL;
    case TYPE_INT:
        return ConsoleVar::TYPE_INT;
    case TYPE_FLOAT:
        return ConsoleVar::TYPE_FLOAT;
    }
    return ConsoleVar::TYPE_INVALID;
}

inline Asura_ClientEntity_ConsoleVar::TYPE Asura_ClientEntity_ConsoleVar::ConvertType(ConsoleVar::TYPE eType)
{
    switch (eType) {
    case ConsoleVar::TYPE_BOOL:
        return TYPE_BOOL;
    case ConsoleVar::TYPE_INT:
        return TYPE_INT;
    case ConsoleVar::TYPE_FLOAT:
        return TYPE_FLOAT;
    }
    return TYPE_INVALID;
}

// Removes this entity's variable from the repository; inlined by the dtor.
void Asura_ClientEntity_ConsoleVar::RemoveConsoleVar()
{
    if (m_szVarName) {
        unsigned int uVarNameHash = m_uVarNameHash;
        m_uVarNameHash = 0;
        if (m_bOwnsConsoleVar) {
            m_bOwnsConsoleVar = false;
            if (!TransferConsoleVar(uVarNameHash, m_iData)) {
                wchar_t wszBuffer[256];
                Asura_PrintfToBfr(wszBuffer, L"%S", 256, true, m_szVarName);
                Asura_CommandConsole::RemoveVar(wszBuffer);
            }
        }
        delete[] m_szVarName;
        m_szVarName = 0;
        m_eType = TYPE_INVALID;
    }
}

inline void Asura_ClientEntity_ConsoleVar::CopyValueToThis()
{
    ConsoleVar *pxVar = GetVar();
    if (pxVar) {
        switch (m_eType) {
        case TYPE_BOOL:
            m_bData = pxVar->m_xData.pbData ? *pxVar->m_xData.pbData : false;
            break;
        case TYPE_INT:
            m_iData = pxVar->m_xData.piData ? *pxVar->m_xData.piData : 0;
            break;
        case TYPE_FLOAT:
            m_fData = pxVar->m_xData.pfData ? *pxVar->m_xData.pfData : 0.0f;
            break;
        }
    }
}

inline void Asura_ClientEntity_ConsoleVar::SetBoolean(ConsoleVar *pxVar, bool bData)
{
    if (pxVar && pxVar->m_eType == ConsoleVar::TYPE_BOOL && pxVar->m_xData.pbData && *pxVar->m_xData.pbData != bData) {
        *pxVar->m_xData.pbData = bData;
        if (pxVar->m_pbModified)
            *pxVar->m_pbModified = true;
    }
}

inline void Asura_ClientEntity_ConsoleVar::SetInteger(ConsoleVar *pxVar, int iNewValue)
{
    if (pxVar && pxVar->m_eType == ConsoleVar::TYPE_INT && pxVar->m_xData.piData) {
        int iOldData = *pxVar->m_xData.piData;
        int iClamped = iNewValue < pxVar->m_xData.iLowerLimit ? pxVar->m_xData.iLowerLimit
                     : iNewValue > pxVar->m_xData.iUpperLimit ? pxVar->m_xData.iUpperLimit : iNewValue;
        if (iOldData != iClamped) {
            *pxVar->m_xData.piData = iClamped;
            if (pxVar->m_pbModified)
                *pxVar->m_pbModified = true;
        }
    }
}

inline void Asura_ClientEntity_ConsoleVar::SetFloat(ConsoleVar *pxVar, float fNewValue)
{
    if (pxVar && pxVar->m_eType == ConsoleVar::TYPE_FLOAT && pxVar->m_xData.pfData) {
        float fOldData = *pxVar->m_xData.pfData;
        float fClamped = fNewValue < pxVar->m_xData.fLowerLimit ? pxVar->m_xData.fLowerLimit
                       : fNewValue > pxVar->m_xData.fUpperLimit ? pxVar->m_xData.fUpperLimit : fNewValue;
        if (fOldData != fClamped) {
            *pxVar->m_xData.pfData = fClamped;
            if (pxVar->m_pbModified)
                *pxVar->m_pbModified = true;
        }
    }
}

inline void Asura_ClientEntity_ConsoleVar::DoSetOperation(ConsoleVar *pxVar, float fData)
{
    if (pxVar) {
        switch (ConvertType(pxVar->m_eType)) {
        case TYPE_BOOL:
            SetBoolean(pxVar, fData != 0.0f);
            break;
        case TYPE_INT:
            SetInteger(pxVar, RoundToInt(fData));
            break;
        case TYPE_FLOAT:
            SetFloat(pxVar, fData);
            break;
        }
    }
}

inline void Asura_ClientEntity_ConsoleVar::DoAddOperation(ConsoleVar *pxVar, float fData)
{
    if (pxVar) {
        switch (ConvertType(pxVar->m_eType)) {
        case TYPE_INT: {
            int iValue = pxVar->m_xData.piData ? *pxVar->m_xData.piData : 0;
            SetInteger(pxVar, iValue + RoundToInt(fData));
            break;
        }
        case TYPE_FLOAT: {
            float fValue = pxVar->m_xData.pfData ? *pxVar->m_xData.pfData : 0.0f;
            SetFloat(pxVar, fValue + fData);
            break;
        }
        }
    }
}

inline void Asura_ClientEntity_ConsoleVar::DoMultiplyOperation(ConsoleVar *pxVar, float fData)
{
    if (pxVar) {
        switch (ConvertType(pxVar->m_eType)) {
        case TYPE_INT: {
            int iValue = pxVar->m_xData.piData ? *pxVar->m_xData.piData : 0;
            SetInteger(pxVar, RoundToInt(iValue * fData));
            break;
        }
        case TYPE_FLOAT: {
            float fValue = pxVar->m_xData.pfData ? *pxVar->m_xData.pfData : 0.0f;
            SetFloat(pxVar, fValue * fData);
            break;
        }
        }
    }
}

inline void Asura_ClientEntity_ConsoleVar::DoToggleBoolean(ConsoleVar *pxVar)
{
    if (pxVar) {
        switch (ConvertType(pxVar->m_eType)) {
        case TYPE_BOOL: {
            bool bValue = pxVar->m_xData.pbData ? *pxVar->m_xData.pbData : false;
            SetBoolean(pxVar, !bValue);
            break;
        }
        case TYPE_INT: {
            int iValue = pxVar->m_xData.piData ? *pxVar->m_xData.piData : 0;
            SetInteger(pxVar, iValue == 0);
            break;
        }
        case TYPE_FLOAT: {
            float fValue = pxVar->m_xData.pfData ? *pxVar->m_xData.pfData : 0.0f;
            SetFloat(pxVar, fValue == 0.0f ? 1.0f : 0.0f);
            break;
        }
        }
    }
}

Asura_ClientEntity_ConsoleVar::Asura_ClientEntity_ConsoleVar(unsigned int uGuid)
    : Asura_Entity_Client(uGuid), m_szVarName(0), m_uVarNameHash(0), m_bOwnsConsoleVar(false), m_eType(TYPE_INVALID),
      m_iData(0), m_uFlags(0)
{
    Classification = AsuraEntityClass_ConsoleVar;
    s_xList.AddToList(this);
}

Asura_ClientEntity_ConsoleVar::~Asura_ClientEntity_ConsoleVar()
{
    RemoveConsoleVar();
    s_xList.RemoveFromList(this);
}

bool Asura_ClientEntity_ConsoleVar::TransferConsoleVarToCode(const wchar_t *wszVarName, ConsoleVar::TYPE eType,
                                                             const ConsoleVar::Data &xData,
                                                             Asura_CommandConsole::REMOVE eRemove)
{
    if (!wszVarName || !wszVarName[0])
    {
        return false;
    }

    if (eType == ConsoleVar::TYPE_INVALID)
    {
        return false;
    }

    char szBuffer[256];
    Asura_PrintfToBfr(szBuffer, "%S", 256, true, wszVarName);

    unsigned int uVarNameHash = Asura_GetHashID(szBuffer);
    if (!uVarNameHash)
    {
        return false;
    }

    for (Asura_Hashed_List_It<Asura_ClientEntity_ConsoleVar> xIt(&s_xList); !xIt.Done(); xIt.Next())
    {
        Asura_ClientEntity_ConsoleVar *pxConsoleVar = xIt.GetCurrent();
        if (pxConsoleVar)
        {
            unsigned int uHash = pxConsoleVar->GetVarNameHash();
            if (uHash == uVarNameHash && pxConsoleVar->m_bOwnsConsoleVar && pxConsoleVar->m_eType != TYPE_INVALID)
            {
                ConsoleVar *pxVar = pxConsoleVar->GetVar();
                if (pxVar)
                {
                    pxVar->m_eRemove = eRemove;
                    pxVar->m_eType = eType;
                    pxVar->m_xData = xData;

                    pxConsoleVar->m_bOwnsConsoleVar = false;
                    return true;
                }
                return false;
            }
        }
    }
    return false;
}

bool Asura_ClientEntity_ConsoleVar::TransferConsoleVar(unsigned int uHash, int iData)
{
    if (uHash)
    {
        for (Asura_Hashed_List_It<Asura_ClientEntity_ConsoleVar> xIt(&s_xList); !xIt.Done(); xIt.Next())
        {
            Asura_ClientEntity_ConsoleVar *pxConsoleVar = xIt.GetCurrent();
            if (pxConsoleVar && !pxConsoleVar->IsDestroyed() && pxConsoleVar->m_uVarNameHash == uHash &&
                !pxConsoleVar->m_bOwnsConsoleVar && pxConsoleVar->m_szVarName && pxConsoleVar->m_eType != TYPE_INVALID)
            {
                pxConsoleVar->m_bOwnsConsoleVar = true;
                pxConsoleVar->m_iData = iData;
                ConsoleVar *pxVar = pxConsoleVar->GetVar();
                if (pxVar)
                {
                    switch (pxConsoleVar->m_eType)
                    {
                    case TYPE_BOOL:
                        pxVar->m_xData.pbData = &pxConsoleVar->m_bData;
                        break;
                    case TYPE_INT:
                        pxVar->m_xData.piData = &pxConsoleVar->m_iData;
                        break;
                    default:
                        pxVar->m_xData.pfData = &pxConsoleVar->m_fData;
                        break;
                    }
                }
                return true;
            }
        }
    }
    return false;
}

void Asura_ClientEntity_ConsoleVar::AddConsoleVar()
{
    if (m_eType != TYPE_INVALID && m_szVarName)
    {
        ConsoleVar *pxVar = GetVar();
        if (pxVar)
        {
            if (m_eType != ConvertType(pxVar->m_eType))
            {
                m_eType = ConvertType(pxVar->m_eType);
            }
            if (!m_bOwnsConsoleVar)
            {
                CopyValueToThis();
            }
        }
        else
        {
            ConsoleVar::Data xData = GetDefaultData(m_eType);
            wchar_t wszBuffer[256];
            Asura_PrintfToBfr(wszBuffer, L"%S", 256, true, m_szVarName);
            bool bAdded = Asura_CommandConsole_VarRepository::Add(wszBuffer, ConvertType(m_eType), xData,
                                                                  Asura_CommandConsole::REMOVE_AT_SHUTDOWN, true);
            if (!bAdded)
            {
                m_eType = TYPE_INVALID;
            }
            m_bOwnsConsoleVar = bAdded;
        }
    }
}

ConsoleVar::Data Asura_ClientEntity_ConsoleVar::GetDefaultData(TYPE eType)
{
    ConsoleVar::Data xData;
    xData.uRestrictions = 0;
    if (eType == TYPE_BOOL)
    {
        xData.pbData = &m_bData;
        xData.iLowerLimit = 0;
        xData.iUpperLimit = 1;
        m_bData = false;
    }
    else if (eType == TYPE_INT)
    {
        xData.piData = &m_iData;
        xData.iLowerLimit = 0x80000000;
        xData.iUpperLimit = 0x7fffffff;
        m_iData = 0;
    }
    else if (eType == TYPE_FLOAT)
    {
        xData.pfData = &m_fData;
        xData.fLowerLimit = -3.4028235e38f;
        xData.fUpperLimit = 3.4028235e38f;
        m_fData = 0.0f;
    }
    return xData;
}

bool Asura_ClientEntity_ConsoleVar::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage && pxMessage->m_usMsgID == ASURA_MSG_CHANGE_CONSOLEVAR)
    {
        const Asura_Message_Change_ConsoleVar *pxData = (const Asura_Message_Change_ConsoleVar *)pxMessage->m_pData;
        if (pxData)
        {
            HandleMessage_Change(pxData);
        }
        return true;
    }
    return Asura_Entity::HandleMessage(pxMessage);
}

void Asura_ClientEntity_ConsoleVar::HandleMessage_Change(const Asura_Message_Change_ConsoleVar *pxData)
{
    if (m_eType == TYPE_INVALID)
    {
        return;
    }

    ConsoleVar *pxVar = GetVar();
    if (pxVar && !pxVar->m_bReadOnly)
    {
        unsigned int uRestrictions = pxVar->m_xData.uRestrictions;
        if (uRestrictions && !Asura_CommandConsole::Project_CheckRestrictions(uRestrictions, false))
        {
            return;
        }

        float fData = pxData->m_fData;
        switch (pxData->m_iFlags & Asura_Message_Change_ConsoleVar::FLAG_OPERATION_MASK)
        {
        case Asura_Message_Change_ConsoleVar::FLAG_OPERATION_SET:
            DoSetOperation(pxVar, fData);
            break;
        case Asura_Message_Change_ConsoleVar::FLAG_OPERATION_ADD:
            DoAddOperation(pxVar, fData);
            break;
        case Asura_Message_Change_ConsoleVar::FLAG_OPERATION_MULTIPLY:
            DoMultiplyOperation(pxVar, fData);
            break;
        case Asura_Message_Change_ConsoleVar::FLAG_OPERATION_TOGGLE_BOOLEAN:
            DoToggleBoolean(pxVar);
            break;
        }
    }
}

void Asura_ClientEntity_ConsoleVar::Create(unsigned int uGuid, Asura_Chunk_Stream &xStream)
{
    Asura_ClientEntity_ConsoleVar *pxConsoleVar = new Asura_ClientEntity_ConsoleVar(uGuid);
    if (pxConsoleVar)
    {
        pxConsoleVar->ReadFromChunkStream(xStream);
    }
}

void Asura_ClientEntity_ConsoleVar::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion = -1;
    xStream >> iVersion;
    Asura_Entity_Server::SkipDataInChunkStream(xStream);

    if (iVersion >= 0)
    {
        int iType = -1;
        xStream >> iType;
        m_eType = (TYPE)iType;

        unsigned int uLength = 0;
        xStream >> uLength;
        if (uLength)
        {
            m_szVarName = new char[uLength + 1];
            for (unsigned int u = 0; u < uLength; u++)
            {
                xStream >> m_szVarName[u];
            }
            xStream.SkipPadding((4 - xStream.GetChunkSize()) & 3);
            m_szVarName[uLength] = 0;
            m_uVarNameHash = Asura_GetHashID(m_szVarName);
        }
    }

    if (iVersion >= 1)
    {
        unsigned int uEntityToTrackGuid;
        xStream >> uEntityToTrackGuid;
        xStream >> m_uFlags;
    }

    AddConsoleVar();
}

// Console-variable list: 16 buckets.
Asura_Hashed_List<Asura_ClientEntity_ConsoleVar> Asura_ClientEntity_ConsoleVar::s_xList(4);
