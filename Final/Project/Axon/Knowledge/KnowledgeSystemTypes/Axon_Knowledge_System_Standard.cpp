// Standard AI knowledge system. Owns vision, hearing and touch senses, created through its own virtual factories;
// every call is forwarded to each. Version 0 chunk data goes through the base senses' own readers.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Knowledge_System_Standard.h"
#include "Axon_Sense_Vision.h"
#include "Axon_Sense_Hearing.h"
#include "Axon_Sense_Touch.h"
#include "Asura_Chunk_Stream.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Knowledge_System_Standard::Axon_Knowledge_System_Standard() : m_pxVision(0), m_pxHearing(0), m_pxTouch(0)
{
}

Axon_Knowledge_System_Standard::~Axon_Knowledge_System_Standard()
{
}

void Axon_Knowledge_System_Standard::InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint)
{
    if (m_pxVision)
        m_pxVision->InitialiseFromBlueprint(xBlueprint);
    if (m_pxHearing)
        m_pxHearing->InitialiseFromBlueprint(xBlueprint);
    if (m_pxTouch)
        m_pxTouch->InitialiseFromBlueprint(xBlueprint);
}

void Axon_Knowledge_System_Standard::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iChunkVersion;
    xStream >> iChunkVersion;
    if (iChunkVersion == 1) {
        if (m_pxVision)
            m_pxVision->ReadFromChunkStream(xStream);
        if (m_pxHearing)
            m_pxHearing->ReadFromChunkStream(xStream);
        if (m_pxTouch)
            m_pxTouch->ReadFromChunkStream(xStream);
    } else if (iChunkVersion == 0) {
        if (m_pxVision)
            m_pxVision->Axon_Sense_Vision::ReadFromChunkStream(xStream);
        if (m_pxHearing)
            m_pxHearing->Axon_Sense_Hearing::ReadFromChunkStream(xStream);
        if (m_pxTouch)
            m_pxTouch->Axon_Sense_Touch::ReadFromChunkStream(xStream);
    }
}

void Axon_Knowledge_System_Standard::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1;
    if (m_pxVision)
        m_pxVision->WriteToChunkStream(xStream);
    if (m_pxHearing)
        m_pxHearing->WriteToChunkStream(xStream);
    if (m_pxTouch)
        m_pxTouch->WriteToChunkStream(xStream);
}

void Axon_Knowledge_System_Standard::Initialise()
{
    m_pxVision = CreateVisionSense();
    m_pxHearing = CreateHearingSense();
    m_pxTouch = CreateTouchSense();
}

void Axon_Knowledge_System_Standard::Update(const float fTimeslice)
{
    if (m_pxVision)
        m_pxVision->Update(fTimeslice);
    if (m_pxHearing)
        m_pxHearing->Update(fTimeslice);
    if (m_pxTouch)
        m_pxTouch->Update(fTimeslice);
}

void Axon_Knowledge_System_Standard::Shutdown()
{
    DestroyVisionSense(m_pxVision);
    DestroyHearingSense(m_pxHearing);
    DestroyTouchSense(m_pxTouch);
}

bool Axon_Knowledge_System_Standard::HandleMessage(const Asura_Message *pxMessage)
{
    bool bHandled = false;
    if (m_pxVision)
        bHandled |= m_pxVision->HandleMessage(pxMessage);
    if (m_pxHearing)
        bHandled |= m_pxHearing->HandleMessage(pxMessage);
    if (m_pxTouch)
        bHandled |= m_pxTouch->HandleMessage(pxMessage);
    return bHandled;
}

Axon_Sense_Vision *Axon_Knowledge_System_Standard::CreateVisionSense()
{
    return new Axon_Sense_Vision(this);
}

void Axon_Knowledge_System_Standard::DestroyVisionSense(Axon_Sense_Vision *&pxSense)
{
    delete pxSense;
    pxSense = 0;
}

Axon_Sense_Hearing *Axon_Knowledge_System_Standard::CreateHearingSense()
{
    return new Axon_Sense_Hearing(this);
}

void Axon_Knowledge_System_Standard::DestroyHearingSense(Axon_Sense_Hearing *&pxSense)
{
    delete pxSense;
    pxSense = 0;
}

Axon_Sense_Touch *Axon_Knowledge_System_Standard::CreateTouchSense()
{
    return new Axon_Sense_Touch(this);
}

void Axon_Knowledge_System_Standard::DestroyTouchSense(Axon_Sense_Touch *&pxSense)
{
    delete pxSense;
    pxSense = 0;
}
