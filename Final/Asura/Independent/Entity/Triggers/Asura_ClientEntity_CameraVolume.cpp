// Client camera volume (classification 51): prioritised set of oriented boxes, optionally owned by one entity. The
// camera calls FindVolume for the highest-priority active volume containing a position. Chunk: version, box count,
// boxes (bounding box, then orientation), and the priority from version 2.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_CameraVolume.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Message.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ClientEntity_CameraVolume>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ClientEntity_CameraVolume> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ClientEntity_CameraVolume>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ClientEntity_CameraVolume> Asura_ClientEntity_CameraVolume::s_xList;

int Asura_CameraMultiVolume::GetChunkBufferSize() const
{
    return m_iNumOBB * sizeof(Asura_OrientedVolume) + 3 * sizeof(int);
}

void Asura_CameraMultiVolume::FillInChunkBuffer(char *&pcChunkBuffer)
{
    *(int *)pcChunkBuffer = 2;
    pcChunkBuffer += sizeof(int);

    *(int *)pcChunkBuffer = m_iNumOBB;
    pcChunkBuffer += sizeof(int);

    for (int i = 0; i < m_iNumOBB; i++)
    {
        *(Asura_Bounding_Box *)pcChunkBuffer = m_pxVolumes[i].m_xBox;
        pcChunkBuffer += sizeof(Asura_Bounding_Box);
        *(Asura_Quat *)pcChunkBuffer = m_pxVolumes[i].m_xOrient;
        pcChunkBuffer += sizeof(Asura_Quat);
    }

    *(int *)pcChunkBuffer = m_iPriority;
    pcChunkBuffer += sizeof(int);
}

void Asura_CameraMultiVolume::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    delete[] m_pxVolumes;
    m_pxVolumes = 0;

    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);

    if (iVersion < 0 || iVersion > 2)
    {
        return;
    }

    if (iVersion == 0)
    {
        m_iNumOBB = 0;
        return;
    }

    m_iNumOBB = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (m_iNumOBB < 0)
    {
        m_iNumOBB = 0;
    }

    if (m_iNumOBB)
    {
        m_pxVolumes = new Asura_OrientedVolume[m_iNumOBB];
        for (int i = 0; i < m_iNumOBB; i++)
        {
            m_pxVolumes[i].m_xBox = *(const Asura_Bounding_Box *)pcChunkBuffer;
            pcChunkBuffer += sizeof(Asura_Bounding_Box);
            m_pxVolumes[i].m_xOrient = *(const Asura_Quat *)pcChunkBuffer;
            pcChunkBuffer += sizeof(Asura_Quat);
        }
    }

    if (iVersion > 1)
    {
        m_iPriority = *(const int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(int);
    }
}

void Asura_CameraMultiVolume::SkipChunk(const char *&pcChunkBuffer)
{
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);

    if (iVersion < 0 || iVersion > 2)
    {
        return;
    }

    if (iVersion == 0)
    {
        return;
    }

    int iNumOBB = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (iNumOBB < 0)
    {
        iNumOBB = 0;
    }

    pcChunkBuffer += iNumOBB * sizeof(Asura_OrientedVolume);

    if (iVersion > 1)
    {
        pcChunkBuffer += sizeof(int);
    }
}

int Asura_CameraMultiVolume::GetChunkBufferSize_V0()
{
    return sizeof(int);
}

void Asura_CameraMultiVolume::FillInChunkBuffer_V0(char *&pcChunkBuffer)
{
    *(int *)pcChunkBuffer = 0;
    pcChunkBuffer += sizeof(int);
}

Asura_ClientEntity_CameraVolume::Asura_ClientEntity_CameraVolume(unsigned int uGuid, const char *&pcChunkBuffer)
    : Asura_ClientEntity_Activatable(uGuid, pcChunkBuffer), m_uOwnerGuid(ASURA_GUID_UNREGISTERED)
{
    Classification = AsuraEntityClass_CameraVolume;
    s_xList.AddToList(this);

    m_xVolume.InitialiseFromChunkBuffer(pcChunkBuffer);
}

Asura_ClientEntity_CameraVolume::~Asura_ClientEntity_CameraVolume()
{
    s_xList.RemoveFromList(this);
}

// 3 / 4 activate / deactivate; once destroyed the volume swallows every message.
bool Asura_ClientEntity_CameraVolume::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage) return false;

    if (IsDestroyed())
    {
        return true;
    }

    switch (pxMessage->m_usMsgID)
    {
    case ASURA_MSG_ACTIVATE:
        if (!m_bActive)
        {
            OnActivation();
            m_bActive = true;
        }
        return true;

    case ASURA_MSG_DEACTIVATE:
        if (m_bActive)
        {
            OnDeactivation();
            m_bActive = false;
        }
        return true;
    }

    return false;
}

void Asura_ClientEntity_CameraVolume::Update()
{
}

// True when active, beats iPriority, unowned or owned by the asking entity, and contains the position. iPriority then
// becomes this volume's priority.
bool Asura_ClientEntity_CameraVolume::CheckVolume(const Asura_Vector_3 &xPosition, int &iPriority,
                                                  unsigned int uGuidRequesting) const
{
    if (!m_bActive) return false;
    if (m_xVolume.m_iPriority <= iPriority) return false;

    if (m_uOwnerGuid != ASURA_GUID_UNREGISTERED && uGuidRequesting != m_uOwnerGuid) return false;

    if (m_xVolume.Contains(xPosition))
    {
        iPriority = m_xVolume.m_iPriority;
        return true;
    }

    return false;
}

// Best volume for a position. The previous volume is tried first, so it wins a priority tie.
Asura_ClientEntity_CameraVolume *Asura_ClientEntity_CameraVolume::FindVolume(const Asura_Vector_3 &xPosition,
                                                                             const unsigned int uPreviousVolume,
                                                                             const unsigned int uGuidRequesting)
{
    int iBestPriority = -1;
    Asura_ClientEntity_CameraVolume *pxBestVolume = 0;

    if (uPreviousVolume != 999)
    {
        Asura_ClientEntity_CameraVolume *pxVolume = FindEntity(uPreviousVolume);
        if (pxVolume)
        {
            if (pxVolume->CheckVolume(xPosition, iBestPriority, uGuidRequesting)) pxBestVolume = pxVolume;
        }
    }

    for (Asura_Hashed_List_ConstIt<Asura_ClientEntity_CameraVolume> xIt(&s_xList); !xIt.Done(); xIt.Next())
    {
        const Asura_ClientEntity_CameraVolume *pxVolume = xIt.GetCurrent();
        if (pxVolume->GetGuid() != uPreviousVolume)
        {
            if (pxVolume->CheckVolume(xPosition, iBestPriority, uGuidRequesting))
                pxBestVolume = const_cast<Asura_ClientEntity_CameraVolume *>(pxVolume);
        }
    }

    return pxBestVolume;
}
