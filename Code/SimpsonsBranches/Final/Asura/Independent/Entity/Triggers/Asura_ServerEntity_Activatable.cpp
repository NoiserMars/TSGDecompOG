// Server activatable entity: server entity with an active flag. 3 / 4 switch it, 2 destroys it, 5 / 10 trigger and
// untrigger it while active. Chunk record: version word (3), the server entity's record, the flag.
// ActivatableWithPosition adds a position and an orientation after its own version word (0).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_ActivatableWithPosition.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerEntity_Activatable::Asura_ServerEntity_Activatable(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_Entity_Server(uGuid)
{
    bool bActive;
    ParseChunkBuffer(pcChunkBuffer, &bActive, this);

    SetInternalActiveFlag(bActive);

    SetNeverUpdateClient();
}

Asura_ServerEntity_Activatable::Asura_ServerEntity_Activatable(unsigned int uGuid)
    : Asura_Entity_Server(uGuid)
{
    SetInternalActiveFlag(true);

    SetNeverUpdateClient();
}

int Asura_ServerEntity_Activatable::GetChunkBufferSize()
{
    return Asura_Entity_Server::GetChunkBufferSize() + sizeof(int) + sizeof(unsigned int);
}

void Asura_ServerEntity_Activatable::FillInChunkBuffer(char *&pcChunkBuffer)
{
    *(int *)pcChunkBuffer = 3;
    pcChunkBuffer += sizeof(int);

    Asura_Entity_Server::FillInChunkBuffer(pcChunkBuffer);

    *(unsigned int *)pcChunkBuffer = IsActive();
    pcChunkBuffer += sizeof(unsigned int);
}

void Asura_ServerEntity_Activatable::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    unsigned int uActive = IsActive();

    xStream << 3;
    Asura_Entity_Server::WriteToChunkStream(xStream);

    xStream << uActive;
}

void Asura_ServerEntity_Activatable::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uActive;

    int iVersion;
    xStream >> iVersion;

    Asura_Entity_Server::ReadFromChunkStream(xStream);

    xStream >> uActive;
    SetActive(uActive != 0);
}

void Asura_ServerEntity_Activatable::ParseChunkBuffer(const char *&pcChunkBuffer, bool *pbActive,
                                                      Asura_Entity_Server *pxServerEntity)
{
    int iVersion;
    iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (iVersion == 1) {
        pcChunkBuffer -= sizeof(int);
        return;
    }

    if (iVersion >= 3) {
        if (pxServerEntity)
            pxServerEntity->Asura_Entity_Server::InitialiseFromChunkBuffer(pcChunkBuffer);
        else
            Asura_Entity_Server::SkipDataInChunkBuffer(pcChunkBuffer);
    }

    unsigned int uActive;
    uActive = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);

    *pbActive = uActive != 0;
}

void Asura_ServerEntity_Activatable::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    bool bActive;
    ParseChunkBuffer(pcChunkBuffer, &bActive, this);

    SetInternalActiveFlag(bActive);
}

bool Asura_ServerEntity_Activatable::HandleMessage(const Asura_Message *pxMessage)
{
    if (IsDestroyed())
        return true;

    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_DESTRUCT:
            OnDestruction();
            SetInternalActiveFlag(false);
            return true;

        case ASURA_MSG_ACTIVATE:
            if (!IsActive()) {
                OnActivation();
                SetInternalActiveFlag(true);
            }
            return true;

        case ASURA_MSG_DEACTIVATE:
            if (IsActive()) {
                OnDeactivation();
                SetInternalActiveFlag(false);
            }
            return true;

        case ASURA_MSG_TRIGGER:
            if (IsActive()) {
                OnTrigger();
            }
            return true;

        case ASURA_MSG_UNTRIGGER:
            if (IsActive()) {
                OnUnTrigger();
            }
            return true;
        }
    }

    return false;
}

void Asura_ServerEntity_Activatable::OnActivation()
{
    SetInternalActiveFlag(true);
}

void Asura_ServerEntity_Activatable::OnDeactivation()
{
    SetInternalActiveFlag(false);
}

void Asura_ServerEntity_Activatable::OnDestruction()
{
    SetAsDestroyed();
    SetInternalActiveFlag(false);
}

template <> inline Asura_Hashed_List<Asura_ServerEntity_ActivatableWithPosition>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_ActivatableWithPosition> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_ActivatableWithPosition>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// The activatable list has 16 buckets.
Asura_Hashed_List<Asura_ServerEntity_ActivatableWithPosition> Asura_ServerEntity_ActivatableWithPosition::s_xList(4);

Asura_ServerEntity_ActivatableWithPosition::Asura_ServerEntity_ActivatableWithPosition(unsigned int uGuid)
    : Asura_ServerEntity_Activatable(uGuid)
{
    m_xPosition.Zero();
    m_xOrientation.Identity();

    s_xList.AddToList(this);
}

Asura_ServerEntity_ActivatableWithPosition::~Asura_ServerEntity_ActivatableWithPosition()
{
    s_xList.RemoveFromList(this);
}

Asura_ServerEntity_ActivatableWithPosition::Asura_ServerEntity_ActivatableWithPosition(unsigned int uGuid,
                                                                                       const char *&pcChunkBuffer)
    : Asura_ServerEntity_Activatable(uGuid, pcChunkBuffer)
{
    pcChunkBuffer += sizeof(int);

    m_xPosition = *(const Asura_Vector_3 *)pcChunkBuffer;
    pcChunkBuffer += sizeof(Asura_Vector_3);
    m_xOrientation = *(const Asura_Matrix_3x3 *)pcChunkBuffer;
    pcChunkBuffer += sizeof(Asura_Matrix_3x3);

    s_xList.AddToList(this);
}

void Asura_ServerEntity_ActivatableWithPosition::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    Asura_ServerEntity_Activatable::InitialiseFromChunkBuffer(pcChunkBuffer);

    pcChunkBuffer += sizeof(int);

    m_xPosition = *(const Asura_Vector_3 *)pcChunkBuffer;
    pcChunkBuffer += sizeof(Asura_Vector_3);
    m_xOrientation = *(const Asura_Matrix_3x3 *)pcChunkBuffer;
    pcChunkBuffer += sizeof(Asura_Matrix_3x3);
}

int Asura_ServerEntity_ActivatableWithPosition::GetChunkBufferSize()
{
    return Asura_ServerEntity_Activatable::GetChunkBufferSize() + sizeof(int) + sizeof(Asura_Vector_3) +
           sizeof(Asura_Matrix_3x3);
}

void Asura_ServerEntity_ActivatableWithPosition::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_ServerEntity_Activatable::FillInChunkBuffer(pcChunkBuffer);

    *(int *)pcChunkBuffer = 0;
    pcChunkBuffer += sizeof(int);
    *(Asura_Vector_3 *)pcChunkBuffer = m_xPosition;
    pcChunkBuffer += sizeof(Asura_Vector_3);
    *(Asura_Matrix_3x3 *)pcChunkBuffer = m_xOrientation;
    pcChunkBuffer += sizeof(Asura_Matrix_3x3);
}

void Asura_ServerEntity_ActivatableWithPosition::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_ServerEntity_Activatable::WriteToChunkStream(xStream);

    xStream << 0;
    xStream << m_xPosition;
    xStream << m_xOrientation;
}

void Asura_ServerEntity_ActivatableWithPosition::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    Asura_ServerEntity_Activatable::ReadFromChunkStream(xStream);

    int iVersion;
    xStream >> iVersion;

    xStream >> m_xPosition;
    xStream >> m_xOrientation;
}
