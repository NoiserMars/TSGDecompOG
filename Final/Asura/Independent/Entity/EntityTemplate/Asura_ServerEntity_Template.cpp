// Entity template (classification 34). Maps named inputs (message 17) and outputs (message 18), by name hash, to static
// message blocks sent from its own guid. One section of the chunk is skipped; versions 6+ end with the server-entity
// data.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_Template.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_Template>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_Template> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_Template>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Template list: 32 buckets.
Asura_Hashed_List<Asura_ServerEntity_Template> Asura_ServerEntity_Template::s_xList(5);

Asura_ServerEntity_Template::Asura_ServerEntity_Template(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_Entity_Server(uGuid)
{
    s_xList.AddToList(this);
    SetNeverUpdates(true);
    m_bMaster = false;
    Classification = AsuraEntityClass_Template;
    SetNeverUpdateClient();

    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    unsigned int uMaster = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    m_bMaster = uMaster != 0;

    m_iNumInputs = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    m_pxInputs = m_iNumInputs ? new Asura_TemplateEntityMessage[m_iNumInputs] : 0;
    for (int i = 0; i < m_iNumInputs; i++) {
        m_pxInputs[i] = *(const Asura_TemplateEntityMessage *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_TemplateEntityMessage);
    }

    m_iNumOutputs = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    m_pxOutputs = m_iNumOutputs ? new Asura_TemplateEntityMessage[m_iNumOutputs] : 0;
    for (int i = 0; i < m_iNumOutputs; i++) {
        m_pxOutputs[i] = *(const Asura_TemplateEntityMessage *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_TemplateEntityMessage);
    }

    int iSkipSize = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    pcChunkBuffer += iSkipSize;

    if (iVersion >= 6)
        Asura_Entity_Server::InitialiseFromChunkBuffer(pcChunkBuffer);
}

Asura_ServerEntity_Template::~Asura_ServerEntity_Template()
{
    s_xList.RemoveFromList(this);
    delete[] m_pxInputs;
    delete[] m_pxOutputs;
}

int Asura_ServerEntity_Template::GetChunkBufferSize()
{
    int iChunkSize = sizeof(int) + sizeof(unsigned int) + sizeof(int) + m_iNumInputs * sizeof(Asura_TemplateEntityMessage) +
                     sizeof(int) + m_iNumOutputs * sizeof(Asura_TemplateEntityMessage) + sizeof(int);
    return iChunkSize + Asura_Entity_Server::GetChunkBufferSize();
}

void Asura_ServerEntity_Template::FillInChunkBuffer(char *&pcChunkBuffer)
{
    *(int *)pcChunkBuffer = 7;
    pcChunkBuffer += sizeof(int);
    *(unsigned int *)pcChunkBuffer = m_bMaster;
    pcChunkBuffer += sizeof(unsigned int);

    *(int *)pcChunkBuffer = m_iNumInputs;
    pcChunkBuffer += sizeof(int);
    for (int i = 0; i < m_iNumInputs; i++) {
        Asura_TemplateEntityMessage xMessage = m_pxInputs[i];
        *(Asura_TemplateEntityMessage *)pcChunkBuffer = xMessage;
        pcChunkBuffer += sizeof(Asura_TemplateEntityMessage);
    }

    *(int *)pcChunkBuffer = m_iNumOutputs;
    pcChunkBuffer += sizeof(int);
    for (int i = 0; i < m_iNumOutputs; i++) {
        Asura_TemplateEntityMessage xMessage = m_pxOutputs[i];
        *(Asura_TemplateEntityMessage *)pcChunkBuffer = xMessage;
        pcChunkBuffer += sizeof(Asura_TemplateEntityMessage);
    }

    *(int *)pcChunkBuffer = 0;
    pcChunkBuffer += sizeof(int);

    Asura_Entity_Server::FillInChunkBuffer(pcChunkBuffer);
}

bool Asura_ServerEntity_Template::HandleMessage(const Asura_Message *pxMessage)
{
    if (IsDestroyed())
        return true;
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_TEMPLATE_TRIGGERINPUT: {
        const unsigned int *puNameHash = (const unsigned int *)pxMessage->m_pData;
        for (int i = 0; i < m_iNumInputs; i++) {
            if (*puNameHash == m_pxInputs[i].m_uNameHash) {
                Asura_StaticMessage_System::s_xHandler.SendMessages(m_pxInputs[i].m_usMessageBlock, Guid, 0.0f);
                break;
            }
        }
        return true;
    }
    case ASURA_MSG_TEMPLATE_TRIGGEROUTPUT: {
        const unsigned int *puNameHash = (const unsigned int *)pxMessage->m_pData;
        for (int i = 0; i < m_iNumOutputs; i++) {
            if (*puNameHash == m_pxOutputs[i].m_uNameHash) {
                Asura_StaticMessage_System::s_xHandler.SendMessages(m_pxOutputs[i].m_usMessageBlock, Guid, 0.0f);
                break;
            }
        }
        return true;
    }
    }
    return false;
}
