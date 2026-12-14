// AI vision. Culls on range, then field of view: the point goes into the sense's own frame and is tested against the
// view frustum's tangents (45 degrees each way by default). Destroying the sense returns known entries to the
// knowledge system's pool.
// NOTE: an entry is removed through a copy of the iterator made before it advances, as the original build needs.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Sense_Vision.h"
#include "Asura_HashedList.h"
#include "Asura_mempool.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Maths.h"
#include "MSL_math.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The vision list uses a specialised constructor and destructor.
template <> inline Asura_Hashed_List<Axon_Knowledge>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Axon_Knowledge> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Axon_Knowledge>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}
Axon_Sense_Vision::Axon_Sense_Vision(Axon_Knowledge_System<Axon_Knowledge> *pxKnowledgeSystem)
    : Axon_Sense<Axon_Knowledge>(pxKnowledgeSystem), m_fRange(0.0f), m_fTanFovX(tan(0.78539819f)),
      m_fTanFovYUp(tan(0.78539819f)), m_fTanFovYDown(tan(0.78539819f)), m_fRangeModifier(1.0f)
{
}

Axon_Sense_Vision::~Axon_Sense_Vision()
{
    DestroyAllKnowledge();
}

void Axon_Sense_Vision::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iChunkVersion;
    xStream >> iChunkVersion;
    if (iChunkVersion == 0)
        xStream >> m_fRangeModifier;
}

void Axon_Sense_Vision::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;
    xStream << m_fRangeModifier;
}

void Axon_Sense_Vision::Update(const float fTimeslice)
{
}

bool Axon_Sense_Vision::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

bool Axon_Sense_Vision::ShouldCullOnRange(const float fRange, const Asura_Vector_3 &xToEntity)
{
    return fRange > m_fRange * m_fRangeModifier;
}

bool Axon_Sense_Vision::ShouldCullOnFOV(const float fRange, const Asura_Vector_3 &xToEntity)
{
    Asura_Matrix_3x3 xOrientMatrix;
    Asura_Maths::OrientationFromDirection(xOrientMatrix, m_xDirection);
    Asura_Vector_3 xLocalSpacePoint = xOrientMatrix.ApplyTranspose(xToEntity);
    return !IsPointInFrustum(xLocalSpacePoint);
}

bool Axon_Sense_Vision::IsPointInFrustum(const Asura_Vector_3 &xPoint)
{
    if (xPoint.z < 0.0f)
        return false;
    float fZX = xPoint.z * m_fTanFovX;
    if (xPoint.x - fZX > 0.0f || -xPoint.x - fZX > 0.0f)
        return false;
    if (xPoint.y < 0.0f) {
        float fZY = xPoint.z * m_fTanFovYUp;
        if (-xPoint.y - fZY > 0.0f)
            return false;
    } else {
        float fZY = xPoint.z * m_fTanFovYDown;
        if (xPoint.y - fZY > 0.0f)
            return false;
    }
    return true;
}

void Axon_Sense_Vision::DestroyAllKnowledge()
{
    Axon_Knowledge *pxKnowledge;
    for (Asura_Hashed_List_UncountedIt<Axon_Knowledge> it(&m_xVisionList); !it.Done();) {
        pxKnowledge = it.GetCurrent();
        if (pxKnowledge) {
            Asura_Hashed_List_UncountedIt<Axon_Knowledge> itCurrent = it;
            it.Next();
            m_xVisionList.RemoveFromList(itCurrent.GetCurrent());
            m_pxKnowledgeSystem->DestroyKnowledge(pxKnowledge);
        }
    }
}
