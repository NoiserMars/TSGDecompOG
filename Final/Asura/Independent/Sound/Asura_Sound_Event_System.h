#ifndef ASURA_SOUND_EVENT_SYSTEM_H
#define ASURA_SOUND_EVENT_SYSTEM_H

// The sound-event system and the sound-event lookup.

class Asura_Vector_3;
class Asura_Sound_Event;
class Asura_Phonon;
class Asura_Sound_Event_Instance;
class Asura_Tracking_Handle_List;
class Asura_Mempool;

// Active-instance count for one instance group, chained per bucket of the instance-count table.
struct Asura_SoundEvent_InstanceCount {
    unsigned int m_uGroupID;                                // 0x00
    unsigned int m_uCount;                                  // 0x04
    Asura_SoundEvent_InstanceCount *m_pxNext;               // 0x08
};
typedef char AsuraSoundEventInstanceCountSize[sizeof(Asura_SoundEvent_InstanceCount) == 12 ? 1 : -1];
// Sound event lookup by hash.
class Asura_Sound_Event_Lookup {
public:
    static const Asura_Sound_Event *FindEvent_CalledByMacro(unsigned int uHash, bool bAssert);
};

//-----------------------------------------------------------------------------
// Purpose: Plays sound events and phonon instances through handles; counts active instances per instance group.
//-----------------------------------------------------------------------------
class Asura_Sound_Event_System {
    static Asura_Sound_Event_Instance *s_pxActiveEventList;
    static Asura_Tracking_Handle_List *s_pxActiveEventHandleList;
public:
    // Default instance limit, from the level's sound-event settings.
    static unsigned int s_uDefaultMaxInstances;
    static bool s_bPaused;
private:
    static Asura_Mempool *s_pxInstanceCountMempool;
    static Asura_SoundEvent_InstanceCount **s_ppxInstanceCountTable;
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void Update();
    static void PlayEvent(const Asura_Sound_Event *pxEvent, int *piHandleOut, const Asura_Vector_3 *pxPos,
                          float fVolumeScale);
    static int CreatePhononInstance(const Asura_Phonon *pxPhonon);
    static void UpdatePhononInstanceParameters(int iHandle, const Asura_Phonon *pxPhonon);
    static void TriggerPhononInstanceEventPlay(int iHandle, const Asura_Phonon *pxPhonon);
    static void Stop(int &iHandleRef);
    static void FinishedWithHandle(int &iHandleRef);
    static bool IsPlaying(int iHandle);
    static bool IsLooping(int iHandle);
    static void UpdatePosition(int iHandle, const Asura_Vector_3 &xPos);
    static void SetVolumeScale(int iHandle, float fScale);
    static void AddToActiveInstanceCount(unsigned int uGroupID);
    static void RemoveFromActiveInstanceCount(unsigned int uGroupID);
    static unsigned int GetNumActiveInstances(unsigned int uGroupID);
private:
    static void UpdateEventInstance(int iHandle);
    static void StopAllWithNoExternalHandleCallback(int iHandle);
};

#endif
