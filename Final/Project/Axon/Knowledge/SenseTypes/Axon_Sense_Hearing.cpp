// AI hearing. Each update forgets what it heard, then (unless deaf, i.e. sensitivity * modifier is zero) turns every
// registered sound it doesn't cull into a new knowledge entry: source, classification and type, position, direction
// from the sense and that distance. Culled = beyond its range scaled by the sense's sensitivity and modifier.
// Knowledge entries come from the knowledge system's pool.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Sense_Hearing.h"
#include "Axon_Sense_Types.h"
#include "Axon_System.h"
#include "Asura_mempool.h"
#include "Asura_Chunk_Stream.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Sense_Hearing::Axon_Sense_Hearing(Axon_Knowledge_System<Axon_Knowledge> *pxKnowledgeSystem)
    : Axon_Sense<Axon_Knowledge>(pxKnowledgeSystem), m_fSensitivity(0.0f), m_fModifier(1.0f)
{
}

Axon_Sense_Hearing::~Axon_Sense_Hearing()
{
    DestroyAllKnowledge();
}

void Axon_Sense_Hearing::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iChunkVersion;
    xStream >> iChunkVersion;
    if (iChunkVersion == ChunkData::CURRENT_VERSION)
        xStream >> m_fModifier;
}

void Axon_Sense_Hearing::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << ChunkData::CURRENT_VERSION;
    xStream << m_fModifier;
}

void Axon_Sense_Hearing::Update(const float fTimeslice)
{
    DestroyAllKnowledge();

    if (m_fSensitivity * m_fModifier == 0.0f)
        return;

    for (Asura_List_ConstIt<Axon_Sound_Registry::SoundEntry> xIterator(Axon_System::s_pxSoundRegistry->GetEntryList());
         !xIterator.Done();) {
        Axon_Sound_Registry::SoundEntry *pxSound = (Axon_Sound_Registry::SoundEntry *)(xIterator.GetCurrent());
        xIterator.Next();

        if (ShouldCullSound(pxSound))
            continue;

        Axon_Knowledge *pxKnowledge = m_pxKnowledgeSystem->CreateKnowledge();
        if (pxKnowledge) {
            pxKnowledge->m_uKnowledgeID = ++Axon_Knowledge_System<Axon_Knowledge>::s_uCurrentKnowledgeID;
            pxKnowledge->m_uSourceGuid = pxSound->m_uSourceGuid;
            pxKnowledge->m_uSourceClassification = pxSound->m_uClassification;
            pxKnowledge->m_iSenseID = AXON_SENSE_TYPE_HEARING;
            pxKnowledge->m_uTypeInformation = pxSound->m_uSoundType;
            pxKnowledge->m_fAge = 0.0f;
            pxKnowledge->m_xPosition = pxSound->m_xPosition;
            pxKnowledge->m_xDirection = pxSound->m_xPosition - m_xPosition;
            pxKnowledge->m_fDistance = pxKnowledge->m_xDirection.Magnitude();

            m_xSoundList.PushHead(pxKnowledge);
        }
    }
}

bool Axon_Sense_Hearing::HandleMessage(const Asura_Message *pxMessage)
{
    return false;
}

bool Axon_Sense_Hearing::ShouldCullSound(const Axon_Sound_Registry::SoundEntry *pxEntry)
{
    float fEffectiveRange = m_fModifier * (pxEntry->m_fRange * m_fSensitivity);
    return (pxEntry->m_xPosition - m_xPosition).MagnitudeSquared() > fEffectiveRange * fEffectiveRange;
}

void Axon_Sense_Hearing::DestroyAllKnowledge()
{
    Asura_List_It<Axon_Knowledge> xIterator(m_xSoundList);
    while (!xIterator.Done()) {
        Axon_Knowledge *pxKnowledge = xIterator.GetCurrent();
        if (pxKnowledge) {
            xIterator.DeleteCurrent();
            m_pxKnowledgeSystem->DestroyKnowledge(pxKnowledge);
        }
    }
}
