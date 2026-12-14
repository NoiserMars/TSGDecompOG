// AI sound registry (sounds the AI can hear). Entries age by the game timeslice and are dropped when their life runs
// out.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Axon_Project_Sound_Registry.h"
#include "Asura_mempool.h"
#include "Asura_Timers.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

int Axon_Sound_Registry::s_iMempoolPageSize = 18;
// How long a registered sound stays audible, in seconds.
float Axon_Sound_Registry::s_fSoundDuration = 2.0f;

// Same empty inline dtor as the one Axon_Project_Sound_Registry.cpp defines.
inline Axon_Sound_Registry::~Axon_Sound_Registry() {}

Axon_Sound_Registry::Axon_Sound_Registry()
    : m_pxEntryMempool(0), m_pxListEntryMempool(0)
{
}

void Axon_Sound_Registry::Initialise()
{
    m_pxEntryMempool = new Asura_ResizingMempool(s_iMempoolPageSize, sizeof(SoundEntry));
    m_pxListEntryMempool = new Asura_ResizingMempool(s_iMempoolPageSize, 4);
}

void Axon_Sound_Registry::Update()
{
    float fTimeslice = Asura_Timers::GetGameTimeSlice();

    Asura_List_It<SoundEntry> xIterator(m_xEntryList);
    while (!xIterator.Done())
    {
        SoundEntry *pxEntry = xIterator.GetCurrent();

        pxEntry->m_fLifeTime -= fTimeslice;
        if (pxEntry->m_fLifeTime < 0.0f)
        {
            xIterator.DeleteCurrent();
            m_pxEntryMempool->Deallocate(pxEntry);
        }
        else
        {
            xIterator.Next();
        }
    }
}

// NOTE: the list-entry pool pointer is cleared twice and the entry pool pointer is left set, as in the original.
void Axon_Sound_Registry::Shutdown()
{
    m_xEntryList.ClearList();
    delete m_pxListEntryMempool;
    m_pxListEntryMempool = 0;
    delete m_pxEntryMempool;
    m_pxListEntryMempool = 0;
}

void Axon_Sound_Registry::Clear()
{
    Asura_List_It<SoundEntry> xIterator(m_xEntryList);
    while (!xIterator.Done())
    {
        SoundEntry *pxEntry = xIterator.GetCurrent();
        xIterator.DeleteCurrent();
        m_pxEntryMempool->Deallocate(pxEntry);
    }
}

void Axon_Sound_Registry::RegisterSound(const unsigned int uSourceGuid, const unsigned int uClassification,
                                        const Asura_Vector_3 &xPosition, const float fRange, const unsigned int uSoundType)
{
    SoundEntry *pxEntry = (SoundEntry *)m_pxEntryMempool->Allocate();
    if (pxEntry)
    {
        pxEntry->m_uSourceGuid = uSourceGuid;
        pxEntry->m_uClassification = uClassification;
        pxEntry->m_xPosition = xPosition;
        pxEntry->m_fRange = fRange;
        pxEntry->m_uSoundType = uSoundType;
        pxEntry->m_fLifeTime = s_fSoundDuration;

        m_xEntryList.PushHead(pxEntry);
    }
}
