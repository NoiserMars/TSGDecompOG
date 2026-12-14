// Server console-variable entity (classification 74); mirrors a console variable between server and clients. Sets the
// value (message 88 on change; unguaranteed changes are rate-limited to one per 0.1 s while the external network is
// active). Can track a time trigger (elapsed or remaining time) or a counted trigger (its counter).
// NOTE: this file is built without file-level deferred inlining, so Update calls the later UpdateFromTrackedEntity
// instead of inlining it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_ConsoleVar.h"
#include "Asura_ClientEntity_ConsoleVar.h"
#include "Asura_ServerEntity_TimeTrigger.h"
#include "Asura_ServerEntity_CountedTrigger.h"
#include "Asura_CombinedList.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Timers.h"
#include "MSL_string.h"
#include "Asura_RGBA_Packing.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_ConsoleVar>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_ConsoleVar> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_ConsoleVar>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Console-variable list: 16 buckets.
Asura_Hashed_List<Asura_ServerEntity_ConsoleVar> Asura_ServerEntity_ConsoleVar::s_xList(4);

Asura_ServerEntity_ConsoleVar::Asura_ServerEntity_ConsoleVar(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), m_eType(Asura_CommandConsole_VarRepository::Var::TYPE_INVALID),
      m_uEntityToTrackGuid(ASURA_GUID_UNREGISTERED), m_uFlags(0), m_fTimeOfLastChangeMessage(0.0f)
{
    Classification = AsuraEntityClass_ConsoleVar;
    s_xList.AddToList(this);
    SetNeverUpdateClient();
}

Asura_ServerEntity_ConsoleVar::~Asura_ServerEntity_ConsoleVar()
{
    s_xList.RemoveFromList(this);
}

void Asura_ServerEntity_ConsoleVar::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1;
    Asura_Entity_Server::WriteToChunkStream(xStream);
    xStream << (int)m_eType;

    Asura_ClientEntity_ConsoleVar *pxClientVar = Asura_ClientEntity_ConsoleVar::FindEntity(GetGuid());
    if (pxClientVar && pxClientVar->m_szVarName)
    {
        const char *szVarName = pxClientVar->m_szVarName;
        unsigned int uLength = strlen(szVarName) + 1;
        xStream << uLength;
        for (unsigned int u = 0; u < uLength; u++)
        {
            xStream << szVarName[u];
        }
        xStream.WritePadding((4 - xStream.GetChunkSize()) & 3, Asura_Chunk_Stream::s_ucPaddingValue);
    }
    else
    {
        xStream << 0u;
    }

    xStream << m_uEntityToTrackGuid;
    xStream << m_uFlags;
}

void Asura_ServerEntity_ConsoleVar::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    Asura_Entity_Server::ReadFromChunkStream(xStream);

    if (iVersion >= 0)
    {
        int iType = -1;
        xStream >> iType;
        m_eType = (Asura_CommandConsole_VarRepository::Var::TYPE)iType;

        unsigned int uLength = 0;
        xStream >> uLength;
        if (uLength)
        {
            xStream.Skip(uLength);
            xStream.SkipPadding((4 - xStream.GetChunkSize()) & 3);
        }
    }

    if (iVersion >= 1)
    {
        xStream >> m_uEntityToTrackGuid;
        xStream >> m_uFlags;
    }
}

bool Asura_ServerEntity_ConsoleVar::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage && pxMessage->m_usMsgID == ASURA_MSG_CHANGE_CONSOLEVAR)
    {
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), true);
        m_fTimeOfLastChangeMessage = Asura_Timers::GetServerAbsoluteTime();
        return true;
    }
    return Asura_Entity_Server::HandleMessage(pxMessage);
}

void Asura_ServerEntity_ConsoleVar::Update()
{
    Asura_Entity_Server::Update();
    if (m_uEntityToTrackGuid != ASURA_GUID_UNREGISTERED)
    {
        UpdateFromTrackedEntity();
    }
}

void Asura_ServerEntity_ConsoleVar::UpdateFromTrackedEntity()
{
    Asura_Entity_Server *pxEntity = Asura_Entity_Server::FindEntity(m_uEntityToTrackGuid);
    if (!pxEntity)
    {
        return;
    }

    switch ((unsigned int)pxEntity->Classification)
    {
    case AsuraEntityClass_TimeTrigger:
        {
            Asura_ServerEntity_TimeTrigger *pxTime = static_cast<Asura_ServerEntity_TimeTrigger *>(pxEntity);
            if (m_uFlags & 1)
            {
                float fElapsedTime = pxTime->Time - pxTime->m_fTimeRemaining;
                SetData(fElapsedTime, true);
            }
            else
            {
                float fTimeRemaining = pxTime->m_fTimeRemaining;
                SetData(fTimeRemaining, true);
            }
        }
        break;
    case AsuraEntityClass_CountedTrigger:
        SetData(static_cast<Asura_ServerEntity_CountedTrigger *>(pxEntity)->m_iCounter);
        break;
    }
}

void Asura_ServerEntity_ConsoleVar::SetData(int iData)
{
    Asura_ClientEntity_ConsoleVar *pxClientVar = Asura_ClientEntity_ConsoleVar::FindEntity(GetGuid());
    Asura_CommandConsole_VarRepository::Var *pxVar =
        pxClientVar ? Asura_CommandConsole_VarRepository::Find(pxClientVar->m_uVarNameHash) : 0;
    if (!pxVar)
    {
        return;
    }

    Asura_CommandConsole_VarRepository::Var::Data &xData = pxVar->m_xData;
    bool bChanged = false;
    switch (pxVar->m_eType)
    {
    case Asura_CommandConsole_VarRepository::Var::TYPE_BOOL:
        if (xData.pbData && *xData.pbData != (iData != 0))
            bChanged = true;
        break;
    case Asura_CommandConsole_VarRepository::Var::TYPE_INT:
        if (xData.piData && *xData.piData != iData)
            bChanged = true;
        break;
    case Asura_CommandConsole_VarRepository::Var::TYPE_FLOAT:
        if (xData.pfData && *xData.pfData != (float)iData)
            bChanged = true;
        break;
    }

    if (bChanged)
    {
        SendChangeMessage((float)iData, true);
    }
}

void Asura_ServerEntity_ConsoleVar::SetData(float fData, bool bChangesEveryFrame)
{
    Asura_ClientEntity_ConsoleVar *pxClientVar = Asura_ClientEntity_ConsoleVar::FindEntity(GetGuid());
    Asura_CommandConsole_VarRepository::Var *pxVar =
        pxClientVar ? Asura_CommandConsole_VarRepository::Find(pxClientVar->m_uVarNameHash) : 0;
    if (!pxVar)
    {
        return;
    }

    Asura_CommandConsole_VarRepository::Var::Data &xData = pxVar->m_xData;
    bool bChanged = false;
    switch (pxVar->m_eType)
    {
    case Asura_CommandConsole_VarRepository::Var::TYPE_BOOL:
        if (xData.pbData && *xData.pbData != (fData != 0.0f))
            bChanged = true;
        break;
    case Asura_CommandConsole_VarRepository::Var::TYPE_INT:
        if (xData.piData && *xData.piData != RoundToInt(fData))
            bChanged = true;
        break;
    case Asura_CommandConsole_VarRepository::Var::TYPE_FLOAT:
        if (xData.pfData && *xData.pfData != fData)
            bChanged = true;
        break;
    }

    if (bChanged)
    {
        SendChangeMessage(fData, !bChangesEveryFrame);
    }
}

void Asura_ServerEntity_ConsoleVar::SendChangeMessage(float fData, bool bGuarantee)
{
    if (!bGuarantee && Asura_Network::s_bExternalNetworkActive)
    {
        float fDelta = Asura_Timers::GetServerAbsoluteTime() - m_fTimeOfLastChangeMessage;
        if (fDelta >= 0.0f && fDelta < 0.1f)
        {
            return;
        }
    }

    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_CHANGE_CONSOLEVAR, 8, 0, 0);
    if (pxMessage)
    {
        unsigned int *puData = (unsigned int *)pxMessage->m_pData;
        if (puData)
        {
            puData[0] = 0;
            *(float *)&puData[1] = fData;
        }
        if (bGuarantee)
        {
            pxMessage->m_bGuaranteed = true;
        }
        Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
        m_fTimeOfLastChangeMessage = Asura_Timers::GetServerAbsoluteTime();
    }
}
