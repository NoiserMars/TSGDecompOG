// AI touch. Touch knowledge ages each update and is dropped after s_fTouchDuration seconds. A new touch takes a pool
// entry from the knowledge system: culled -> back to the pool; source already known -> that entry is refreshed
// instead; otherwise it joins the touch list, keyed by source. Touch damage is unused.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Sense_Touch.h"
#include "Axon_Sense_Types.h"
#include "Asura_HashedList.h"
#include "Asura_mempool.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

float Axon_Sense_Touch::s_fTouchDuration = 2.0f;

// The touch list uses a specialised constructor and destructor.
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
// Live (not deleted) touch entry from a source, if any; none for no source (999).
static inline Axon_Knowledge *FindTouchKnowledge(Asura_Hashed_List<Axon_Knowledge> &xList, unsigned int uSourceGuid)
{
    Axon_Knowledge *pxKnowledge;
    Asura_Hashed_Node<Axon_Knowledge> *node;
    if (uSourceGuid == ASURA_GUID_UNREGISTERED) return 0;
    for (node = xList.m_ppxHeadOfList[uSourceGuid & (xList.m_uHashSize - 1)]; node; node = node->m_pxNext) {
        pxKnowledge = node->m_pxObject;
        if (uSourceGuid == pxKnowledge->m_uSourceGuid && !node->m_bDeleted)
            return pxKnowledge;
    }
    return 0;
}

Axon_Sense_Touch::Axon_Sense_Touch(Axon_Knowledge_System<Axon_Knowledge> *pxKnowledgeSystem)
    : Axon_Sense<Axon_Knowledge>(pxKnowledgeSystem), m_fSensitivity(0.0f), m_fModifier(1.0f)
{
}

Axon_Sense_Touch::~Axon_Sense_Touch()
{
    DestroyAllKnowledge();
}

void Axon_Sense_Touch::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iChunkVersion;
    xStream >> iChunkVersion;
    if (iChunkVersion == 0)
        xStream >> m_fModifier;
}

void Axon_Sense_Touch::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0;
    xStream << m_fModifier;
}

void Axon_Sense_Touch::Update(const float fTimeslice)
{
    Axon_Knowledge *pxKnowledge;
    for (Asura_Hashed_List_UncountedIt<Axon_Knowledge> it(&m_xTouchList); !it.Done();) {
        pxKnowledge = it.GetCurrent();
        pxKnowledge->m_fAge += fTimeslice;
        if (pxKnowledge->m_fAge >= s_fTouchDuration) {
            Asura_Hashed_List_UncountedIt<Axon_Knowledge> itCurrent = it;
            it.Next();
            m_xTouchList.RemoveFromList(itCurrent.GetCurrent());
            m_pxKnowledgeSystem->DestroyKnowledge(pxKnowledge);
        } else {
            it.Next();
        }
    }
}

bool Axon_Sense_Touch::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

void Axon_Sense_Touch::NewTouchData(const unsigned int uSourceGuid, const unsigned int uClassification, const float fDamage,
                                    const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xDirection,
                                    const unsigned int uDamageType)
{
    Axon_Knowledge *pxKnowledge = m_pxKnowledgeSystem->CreateKnowledge();
    if (pxKnowledge) {
        pxKnowledge->Reset();
        pxKnowledge->m_uKnowledgeID = ++Axon_Knowledge_System<Axon_Knowledge>::s_uCurrentKnowledgeID;
        pxKnowledge->m_uSourceGuid = uSourceGuid;
        pxKnowledge->m_uSourceClassification = uClassification;
        pxKnowledge->m_iSenseID = AXON_SENSE_TYPE_TOUCH;
        pxKnowledge->m_uTypeInformation = uDamageType;
        pxKnowledge->m_fAge = 0.0f;
        pxKnowledge->m_xPosition = xPosition;
        pxKnowledge->m_xDirection = xDirection;
    }
    if (ShouldCullTouch(*pxKnowledge)) {
        m_pxKnowledgeSystem->DestroyKnowledge(pxKnowledge);
        return;
    }
    Axon_Knowledge *pxExisting = FindTouchKnowledge(m_xTouchList, uSourceGuid);
    if (pxExisting) {
        m_pxKnowledgeSystem->DestroyKnowledge(pxKnowledge);
        pxExisting->m_uTypeInformation = uDamageType;
        pxExisting->m_fAge = 0.0f;
        pxExisting->m_xPosition = xPosition;
        pxExisting->m_xDirection = xDirection;
    } else {
        m_xTouchList.AddToList(pxKnowledge);
    }
}

bool Axon_Sense_Touch::ShouldCullTouch(Axon_Knowledge &xKnowledge)
{
    return m_fSensitivity * m_fModifier == 0.0f;
}

void Axon_Sense_Touch::DestroyAllKnowledge()
{
    Axon_Knowledge *pxKnowledge;
    for (Asura_Hashed_List_UncountedIt<Axon_Knowledge> it(&m_xTouchList); !it.Done();) {
        pxKnowledge = it.GetCurrent();
        if (pxKnowledge) {
            Asura_Hashed_List_UncountedIt<Axon_Knowledge> itCurrent = it;
            it.Next();
            m_xTouchList.RemoveFromList(itCurrent.GetCurrent());
            m_pxKnowledgeSystem->DestroyKnowledge(pxKnowledge);
        }
    }
}
