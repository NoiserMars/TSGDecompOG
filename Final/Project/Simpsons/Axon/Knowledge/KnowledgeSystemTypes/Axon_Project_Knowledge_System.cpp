// Project AI knowledge system. Standard knowledge system plus the game's hearing, touch and vision senses.
// Each update puts the senses at the actor's position, looking along its orientation's z axis.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Sense_Hearing.h"
#include "Axon_Project_Sense_Touch.h"
#include "Axon_Project_Sense_Vision.h"
#include "Axon_BehaviourViews.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Matrix_3x3.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Project_Knowledge_System::Axon_Project_Knowledge_System(Axon_Project_Brain *pxBrain)
{
    m_pxBrain = pxBrain;
    m_pxProjectHearing = 0;
    m_pxProjectTouch = 0;
    m_pxProjectVision = 0;
}

Axon_Project_Knowledge_System::~Axon_Project_Knowledge_System()
{
}

void Axon_Project_Knowledge_System::InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint)
{
    Axon_Knowledge_System_Standard::InitialiseFromBlueprint(xBlueprint);
}

void Axon_Project_Knowledge_System::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iChunkVersion;
    xStream >> iChunkVersion;
    Axon_Knowledge_System_Standard::ReadFromChunkStream(xStream);
    if (iChunkVersion == 0) {
        if (m_pxProjectHearing)
            m_pxProjectHearing->ReadFromChunkStream(xStream);
        if (m_pxProjectTouch)
            m_pxProjectTouch->ReadFromChunkStream(xStream);
        if (m_pxProjectVision)
            m_pxProjectVision->ReadFromChunkStream(xStream);
    }
}

void Axon_Project_Knowledge_System::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1;
    Axon_Knowledge_System_Standard::WriteToChunkStream(xStream);
}

void Axon_Project_Knowledge_System::Initialise()
{
    Axon_Knowledge_System_Standard::Initialise();
    m_pxProjectHearing = (Axon_Project_Sense_Hearing *)m_pxHearing;
    m_pxProjectTouch = (Axon_Project_Sense_Touch *)m_pxTouch;
    m_pxProjectVision = (Axon_Project_Sense_Vision *)m_pxVision;
}

void Axon_Project_Knowledge_System::Update(const float fTimeslice)
{
    Simp_ServerEntity_Actor *pxActor = m_pxBrain->m_pxMyServerActor;
    if (pxActor) {
        Asura_Vector_3 xPosition = *pxActor->GetPosition();
        Asura_Vector_3 xDirection = Asura_Vector_3(0.0f, 0.0f, 1.0f) * *pxActor->GetOrientation();
        if (m_pxProjectHearing) {
            m_pxProjectHearing->m_xPosition = xPosition;
            m_pxProjectHearing->m_xDirection = xDirection;
        }
        if (m_pxProjectTouch) {
            m_pxProjectTouch->m_xPosition = xPosition;
            m_pxProjectTouch->m_xDirection = xDirection;
        }
        if (m_pxProjectVision) {
            m_pxProjectVision->m_xPosition = xPosition;
            m_pxProjectVision->m_xDirection = xDirection;
        }
    }
    Axon_Knowledge_System_Standard::Update(fTimeslice);
}

bool Axon_Project_Knowledge_System::HandleMessage(const Asura_Message *pxMessage)
{
    bool bHandled = false;
    bHandled |= m_pxVision->HandleMessage(pxMessage);
    bHandled |= m_pxHearing->HandleMessage(pxMessage);
    bHandled |= m_pxTouch->HandleMessage(pxMessage);
    bHandled |= Axon_Knowledge_System_Standard::HandleMessage(pxMessage);
    return bHandled;
}

Axon_Sense_Hearing *Axon_Project_Knowledge_System::CreateHearingSense()
{
    return new Axon_Project_Sense_Hearing(this);
}

void Axon_Project_Knowledge_System::DestroyHearingSense(Axon_Sense_Hearing *&pxSense)
{
    delete pxSense;
    pxSense = 0;
}

Axon_Sense_Touch *Axon_Project_Knowledge_System::CreateTouchSense()
{
    return new Axon_Project_Sense_Touch(this);
}

void Axon_Project_Knowledge_System::DestroyTouchSense(Axon_Sense_Touch *&pxSense)
{
    delete pxSense;
    pxSense = 0;
}

Axon_Sense_Vision *Axon_Project_Knowledge_System::CreateVisionSense()
{
    return new Axon_Project_Sense_Vision(this);
}

void Axon_Project_Knowledge_System::DestroyVisionSense(Axon_Sense_Vision *&pxSense)
{
    delete pxSense;
    pxSense = 0;
}

void Axon_Project_Knowledge_System::CreateTouchKnowledge(const unsigned int uSourceGuid, const unsigned int uClassification,
                                                         const float fDamage, const Asura_Vector_3 &xPosition,
                                                         const Asura_Vector_3 &xDirection, const unsigned int uDamageType)
{
    m_pxTouch->NewTouchData(uSourceGuid, uClassification, fDamage, xPosition, xDirection, uDamageType);
}

void Axon_Project_Knowledge_System::DestroyKnowledgeByGuid(const unsigned int uGuid)
{
    if (m_pxProjectVision)
        m_pxProjectVision->DestroyKnowledgeByGuid(uGuid);
    if (m_pxProjectHearing)
        m_pxProjectHearing->DestroyKnowledgeByGuid(uGuid);
    if (m_pxProjectTouch)
        m_pxProjectTouch->DestroyKnowledgeByGuid(uGuid);
}

void Axon_Project_Knowledge_System::DestroyAllKnowledge()
{
    if (m_pxProjectVision)
        m_pxProjectVision->DestroyAllKnowledge();
    if (m_pxProjectHearing)
        m_pxProjectHearing->DestroyAllKnowledge();
    if (m_pxProjectTouch)
        m_pxProjectTouch->DestroyAllKnowledge();
}
