// Sound event system. Events play on a pool of 128 instances tracked by handle, updated every frame (nothing updates
// while paused); instances no caller holds a handle to are stopped and released. An event is refused if too few
// voices are free, it's out of hearing range, or its instance group is at its limit (the global default when the
// event sets none; no limit when that is 0 too).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Handle.h"
#include "Asura_mempool.h"
#include "Asura_Sound_Event.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_Sound_Event_Playback.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_Sound_Mixer.h"
#include "Asura_Sound_System.h"
#include "Asura_Phonon.h"

extern "C" void *memset(void *pvDestination, int iValue, unsigned long uSize);   // MSL string.h

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The mixer's Update result for this frame's instance updates.
static bool g_bMixerChanged;

Asura_Sound_Event_Instance *Asura_Sound_Event_System::s_pxActiveEventList;
Asura_Tracking_Handle_List *Asura_Sound_Event_System::s_pxActiveEventHandleList;
unsigned int Asura_Sound_Event_System::s_uDefaultMaxInstances;
bool Asura_Sound_Event_System::s_bPaused;
Asura_Mempool *Asura_Sound_Event_System::s_pxInstanceCountMempool;
Asura_SoundEvent_InstanceCount **Asura_Sound_Event_System::s_ppxInstanceCountTable;

// Header inlines defined here.
inline int Asura_Handle_List::GetNumberOfActiveHandles() const
{
    return Position;
}

// Calls the function for every active handle, the last one first.
inline void Asura_Tracking_Handle_List::Traverse(void (*function)(int))
{
    for (int i = Position - 1; i >= 0; --i)
        function(List[i]);
}


// The voices in use are the two playing lists' active handles (none before the lists exist).
inline int Asura_Sound_System::GetNumberOfPlayingSounds()
{
    if (s_pxPlayingSoundHandleListWithEQ)
        return s_pxPlayingSoundHandleListWithEQ->GetNumberOfActiveHandles() +
               s_pxPlayingSoundHandleListWithoutEQ->GetNumberOfActiveHandles();
    return 0;
}

inline int Asura_Sound_System::GetNumberOfFreeSounds()
{
    return s_iMaxPlayingSounds - GetNumberOfPlayingSounds();
}

// The explicit instance group, else the event's own hash.
inline unsigned int Asura_Sound_Event::GetInstanceGroupID() const
{
    return m_uInstanceGroupID ? m_uInstanceGroupID : m_uHashID;
}

// The active instance count of a group (one bucket of the 32-entry table), 0 when the group has no counter.
inline unsigned int Asura_Sound_Event_System::GetNumActiveInstances(unsigned int uGroupID)
{
    for (const Asura_SoundEvent_InstanceCount *pxCount = s_ppxInstanceCountTable[uGroupID & 31]; pxCount;
         pxCount = pxCount->m_pxNext) {
        if (pxCount->m_uGroupID == uGroupID)
            return pxCount->m_uCount;
    }
    return 0;
}

const Asura_Sound_Event *Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(unsigned int uHash, bool bAssert)
{
    return Asura_Sound_Event_Storage::s_xHandler.FindEvent(uHash);
}

// Updates one active instance. Stopped playing and no caller holds a handle -> stopped, handle released.
// Inlined by Update.
void Asura_Sound_Event_System::UpdateEventInstance(int iHandle)
{
    if (s_pxActiveEventHandleList && s_pxActiveEventList) {
        Asura_Sound_Event_Instance &xInstance = s_pxActiveEventList[iHandle];
        xInstance.Update(g_bMixerChanged);
        if (!xInstance.m_bPlaying && xInstance.m_bNoExternalHandle) {
            xInstance.Stop();
            s_pxActiveEventHandleList->ReleaseHandle(iHandle);
        }
    }
}

void Asura_Sound_Event_System::Initialise()
{
    Asura_Sound_Mixer_System::Initialise();
    s_pxActiveEventList = new Asura_Sound_Event_Instance[128];
    s_pxActiveEventHandleList = new Asura_Tracking_Handle_List(128);
    // 64 group counters and the 32 table buckets.
    s_pxInstanceCountMempool = new Asura_Mempool(sizeof(Asura_SoundEvent_InstanceCount), 64);
    s_ppxInstanceCountTable = new Asura_SoundEvent_InstanceCount *[32];
    memset(s_ppxInstanceCountTable, 0, 32 * sizeof(Asura_SoundEvent_InstanceCount *));
}

void Asura_Sound_Event_System::Reset()
{
    Asura_Sound_Mixer_System::Reset();
    if (s_pxActiveEventHandleList)
    {
        s_pxActiveEventHandleList->Traverse(StopAllWithNoExternalHandleCallback);
    }
    Asura_Sound_Event_Storage::Reset();
}

void Asura_Sound_Event_System::Shutdown()
{
    if (s_pxActiveEventHandleList)
    {
        s_pxActiveEventHandleList->Traverse(StopAllWithNoExternalHandleCallback);
    }
    delete[] s_pxActiveEventList;
    s_pxActiveEventList = 0;
    delete s_pxActiveEventHandleList;
    s_pxActiveEventHandleList = 0;
    delete s_pxInstanceCountMempool;
    s_pxInstanceCountMempool = 0;
    delete[] s_ppxInstanceCountTable;
    s_ppxInstanceCountTable = 0;
    Asura_Sound_Mixer_System::Shutdown();
    Asura_Sound_Event_Storage::Shutdown();
}

void Asura_Sound_Event_System::Update()
{
    // Nothing updates while paused, g_bMixerChanged included.
    if (s_bPaused)
    {
        return;
    }
    g_bMixerChanged = Asura_Sound_Mixer_System::Update();
    if (s_pxActiveEventHandleList)
    {
        s_pxActiveEventHandleList->Traverse(UpdateEventInstance);
    }
    g_bMixerChanged = false;
}

void Asura_Sound_Event_System::PlayEvent(const Asura_Sound_Event *pxEvent, int *piHandleOut,
                                         const Asura_Vector_3 *pxPos, float fVolumeScale)
{
    if (!pxEvent)
    {
        if (piHandleOut)
        {
            *piHandleOut = -1;
        }
        return;
    }
    if (pxEvent->m_bEndlessPlayback && !piHandleOut)
    {
        return;
    }
    // Refused on: too few free voices; out of hearing range; the event's group at its instance limit (global default
    // when the event sets none; no limit when that is 0 too).
    bool bDontPlay = false;
    if ((int)pxEvent->m_uMinFreeVoices > Asura_Sound_System::GetNumberOfFreeSounds())
    {
        bDontPlay = true;
    }
    if (!bDontPlay && !pxEvent->m_bEndlessPlayback && pxPos && pxEvent->m_fMaxOuterRadius < 1.0e30f)
    {
        if (!Asura_Sound_System::IsSphereInRange(*pxPos, pxEvent->m_fMaxOuterRadius))
        {
            bDontPlay = true;
        }
    }
    if (!bDontPlay)
    {
        unsigned int uMaxInstances = pxEvent->m_uMaxInstances;
        if (uMaxInstances == 0)
        {
            uMaxInstances = s_uDefaultMaxInstances;
        }
        if (uMaxInstances != 0 && GetNumActiveInstances(pxEvent->GetInstanceGroupID()) >= uMaxInstances)
        {
            bDontPlay = true;
        }
    }
    if (bDontPlay)
    {
        if (piHandleOut)
        {
            *piHandleOut = -1;
        }
        return;
    }
    int iHandle = -1;
    bool bGotHandle = s_pxActiveEventHandleList ? s_pxActiveEventHandleList->GetNewHandle(iHandle) : false;
    if (piHandleOut)
    {
        *piHandleOut = iHandle;
    }
    if (bGotHandle)
    {
        if (s_pxActiveEventList)
        {
            s_pxActiveEventList[iHandle].Play(pxEvent, pxPos, fVolumeScale);
            s_pxActiveEventList[iHandle].m_bNoExternalHandle = !piHandleOut;
        }
    }
}

int Asura_Sound_Event_System::CreatePhononInstance(const Asura_Phonon *pxPhonon)
{
    if (!pxPhonon->m_pxEvent)
    {
        return -1;
    }
    int iHandle = -1;
    if (s_pxActiveEventHandleList && s_pxActiveEventList)
    {
        bool bGotHandle = s_pxActiveEventHandleList->GetNewHandle(iHandle);
        if (bGotHandle)
        {
            s_pxActiveEventList[iHandle].m_bNoExternalHandle = false;
        }
    }
    return iHandle;
}

void Asura_Sound_Event_System::UpdatePhononInstanceParameters(int iHandle, const Asura_Phonon *pxPhonon)
{
}

void Asura_Sound_Event_System::TriggerPhononInstanceEventPlay(int iHandle, const Asura_Phonon *pxPhonon)
{
    if (s_pxActiveEventHandleList)
    {
        // The voice and instance limits of PlayEvent, without its range test.
        const Asura_Sound_Event *pxEvent = pxPhonon->m_pxEvent;
        if ((int)pxEvent->m_uMinFreeVoices > Asura_Sound_System::GetNumberOfFreeSounds())
        {
            return;
        }
        unsigned int uMaxInstances = pxEvent->m_uMaxInstances;
        if (uMaxInstances == 0)
        {
            uMaxInstances = s_uDefaultMaxInstances;
        }
        if (uMaxInstances != 0 && GetNumActiveInstances(pxEvent->GetInstanceGroupID()) >= uMaxInstances)
        {
            return;
        }
        s_pxActiveEventList[iHandle].Stop();
        s_pxActiveEventList[iHandle].Play(pxPhonon);
    }
}

void Asura_Sound_Event_System::Stop(int &iHandleRef)
{
    if (iHandleRef == -1)
    {
        return;
    }
    if (s_pxActiveEventHandleList && s_pxActiveEventList)
    {
        s_pxActiveEventList[iHandleRef].Stop();
        s_pxActiveEventHandleList->ReleaseHandle(iHandleRef);
    }
    iHandleRef = -1;
}

void Asura_Sound_Event_System::FinishedWithHandle(int &iHandleRef)
{
    if (!s_pxActiveEventHandleList || !s_pxActiveEventList)
    {
        return;
    }
    if (s_pxActiveEventList[iHandleRef].IsLooping())
    {
        s_pxActiveEventList[iHandleRef].Stop();
    }
    s_pxActiveEventList[iHandleRef].m_bNoExternalHandle = true;
    iHandleRef = -1;
}

bool Asura_Sound_Event_System::IsPlaying(int iHandle)
{
    if (!s_pxActiveEventHandleList || !s_pxActiveEventList)
    {
        return false;
    }
    return s_pxActiveEventList[iHandle].m_bPlaying;
}

bool Asura_Sound_Event_System::IsLooping(int iHandle)
{
    if (!s_pxActiveEventHandleList || !s_pxActiveEventList)
    {
        return false;
    }
    return s_pxActiveEventList[iHandle].IsLooping();
}

void Asura_Sound_Event_System::UpdatePosition(int iHandle, const Asura_Vector_3 &xPos)
{
    if (!s_pxActiveEventHandleList || !s_pxActiveEventList)
    {
        return;
    }
    s_pxActiveEventList[iHandle].SetPosition(xPos);
}

void Asura_Sound_Event_System::SetVolumeScale(int iHandle, float fScale)
{
    if (!s_pxActiveEventHandleList || !s_pxActiveEventList)
    {
        return;
    }
    s_pxActiveEventList[iHandle].SetVolumeScale(fScale);
}

// Stops every instance no caller holds a handle to; Reset and Shutdown inline it.
void Asura_Sound_Event_System::StopAllWithNoExternalHandleCallback(int iHandle)
{
    if (s_pxActiveEventHandleList && s_pxActiveEventList && s_pxActiveEventList[iHandle].m_bNoExternalHandle) {
        Stop(iHandle);
    }
}

// Raises the group's counter, or pushes a new one from the pool onto the front of its bucket.
void Asura_Sound_Event_System::AddToActiveInstanceCount(unsigned int uGroupID)
{
    for (Asura_SoundEvent_InstanceCount *pxCount = s_ppxInstanceCountTable[uGroupID & 31]; pxCount;
         pxCount = pxCount->m_pxNext) {
        if (pxCount->m_uGroupID == uGroupID) {
            pxCount->m_uCount++;
            return;
        }
    }
    Asura_SoundEvent_InstanceCount *pxNewCount = (Asura_SoundEvent_InstanceCount *)s_pxInstanceCountMempool->Allocate();
    pxNewCount->m_uGroupID = uGroupID;
    pxNewCount->m_uCount = 1;
    pxNewCount->m_pxNext = s_ppxInstanceCountTable[uGroupID & 31];
    s_ppxInstanceCountTable[uGroupID & 31] = pxNewCount;
}

// Lowers the group's counter; at 0 it's unlinked and returned to the pool.
void Asura_Sound_Event_System::RemoveFromActiveInstanceCount(unsigned int uGroupID)
{
    Asura_SoundEvent_InstanceCount **ppxLink = &s_ppxInstanceCountTable[uGroupID & 31];
    Asura_SoundEvent_InstanceCount *pxCount;
    while ((pxCount = *ppxLink) != 0) {
        if (pxCount->m_uGroupID == uGroupID) {
            if (--pxCount->m_uCount == 0) {
                *ppxLink = pxCount->m_pxNext;
                s_pxInstanceCountMempool->Deallocate(pxCount);
            }
            return;
        }
        ppxLink = &pxCount->m_pxNext;
    }
}
