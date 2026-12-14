#ifndef ASURA_SOUND_EVENT_PLAYBACK_H
#define ASURA_SOUND_EVENT_PLAYBACK_H

// Sound-event playback. Playing event instances + the controllers that play their playables.
#include "Asura_Vector_3.h"
#include "Asura_Sound_Event.h"   // Asura_Sound_PlayParams

class Asura_Sound_Event;
class Asura_Sound_Event_Controller;
class Asura_Sound_Playable;
class Asura_Sound_Sample;
class Asura_Phonon;
// Variable-playback controller state. Current + target volume and pitch, time to next change, rates of change,
// the sample's own volume and pitch.
class Asura_Sound_VariablePlayParams {
public:
    float m_fVolume;                                                                   // 0x00
    float m_fPitch;                                                                    // 0x04
    float m_fTargetVolume;                                                             // 0x08
    float m_fTargetPitch;                                                              // 0x0C
    float m_fVolumeTimer;                                                              // 0x10
    float m_fPitchTimer;                                                               // 0x14
    float m_fVolumeRateOfChange;                                                       // 0x18
    float m_fPitchRateOfChange;                                                        // 0x1C
    float m_fSampleVolume;                                                             // 0x20
    float m_fSamplePitch;                                                              // 0x24
};
typedef char AsuraSoundVariablePlayParamsSize[sizeof(Asura_Sound_VariablePlayParams) == 0x28 ? 1 : -1];
// Playing sound-event instance. Pos, volume / pitch scales, instance group, phonon it plays on, controllers.
class Asura_Sound_Event_Instance {
public:
    Asura_Sound_Event_Instance();
    ~Asura_Sound_Event_Instance();
    void Update(bool bMixerChanged);
    void Play(const Asura_Sound_Event *pxEvent, const Asura_Vector_3 *pxPos, float fVolumeScale);
    void Play(const Asura_Phonon *pxPhonon);
    void Stop();
    void SetPosition(const Asura_Vector_3 &xPos);
    void SetVolumeScale(float fVolScale);
    bool IsLooping() const;
    float GetVolumeScale() const { return m_fVolumeScale; }
    float GetPitchScale() const { return m_fPitchScale; }
    bool GetUsePosition() const { return m_bUsePosition; }
    const Asura_Vector_3 &GetPosition() const { return m_xPosition; }
    const Asura_Phonon *GetPhonon() const { return m_pxPhonon; }
    // Adds a controller that's playing a sound; max four.
    void AddPlayController(Asura_Sound_Event_Controller *pxController)
    {
        if (m_uNumPlayControllers < 4)
            m_apxPlayController[m_uNumPlayControllers++] = pxController;
    }
    // Removes a controller; the last one moves into its slot.
    void RemovePlayController(Asura_Sound_Event_Controller *pxController)
    {
        for (unsigned int u = 0; u < m_uNumPlayControllers; u++) {
            if (m_apxPlayController[u] == pxController) {
                m_apxPlayController[u] = m_apxPlayController[m_uNumPlayControllers - 1];
                m_apxPlayController[m_uNumPlayControllers - 1] = 0;
                m_uNumPlayControllers--;
            }
        }
    }
private:
    void Reset();
public:

    bool m_bNoExternalHandle;                                                          // 0x00
    bool m_bPlaying;                                                                   // 0x01
private:
    bool m_bUsePosition;                                                               // 0x02
    Asura_Vector_3 m_xPosition;                                                        // 0x04
    float m_fVolumeScale;                                                              // 0x10
    float m_fPitchScale;                                                               // 0x14
    unsigned int m_uInstanceGroupID;                                                   // 0x18
public:
    const Asura_Phonon *m_pxPhonon;                                                    // 0x1C
private:
    Asura_Sound_Event_Controller *m_apxFirstController[4];                            // 0x20
    Asura_Sound_Event_Controller *m_apxPlayController[4];                             // 0x30
    unsigned int m_uNumPlayControllers;                                                // 0x40
};
typedef char AsuraSoundEventInstanceSize[sizeof(Asura_Sound_Event_Instance) == 68 ? 1 : -1];
typedef char AsuraSoundEventInstancePhonon[(unsigned int)&((Asura_Sound_Event_Instance *)0)->m_pxPhonon == 28 ? 1 : -1];
// Plays one of an event's playables for an instance: a sample via a sound-system handle, or an event via up to four
// sub-controllers. Keeps its starting play params so a looping event can restart, plus variable-playback state if
// the event varies volume and pitch.
class Asura_Sound_Event_Controller {
public:
    Asura_Sound_Event_Controller();
    void Initialise();
    // Stops the sound, frees the variable-playback state.
    void Shutdown();
    void Play(const Asura_Sound_Playable *pxPlayable, bool bGeneratePlayParams, const Asura_Sound_Event *pxEvent,
              Asura_Sound_Event_Instance *pxOwner);
    bool Update(bool bMixerChanged);
    bool IsLooping() const;
    void VolumeScaleUpdated(float fVolumeScale);
    void PositionUpdated(const Asura_Vector_3 &xPos);
    void SetCurrentItem(unsigned int uItem) { m_uCurrentItem = uItem; }
    const Asura_Sound_Event *GetEvent() const { return m_pxEvent; }
    bool IsActive() const { return m_bActive; }
private:
    void CreateSound(const Asura_Sound_Sample *pxSample, bool bLooping, const Asura_Sound_PlayParams &xParams);
    void StopPlaying();
    void UpdateWhilePlaying(bool bMixerChanged);
    bool IsPlaying() const;

    const Asura_Sound_Event *m_pxEvent;                                                // 0x00
    Asura_Sound_Event_Instance *m_pxOwner;                                             // 0x04
    bool m_bSoundIsLooping;                                                            // 0x08
    bool m_bSoundUsesPosition;                                                         // 0x09
    bool m_bActive;                                                                    // 0x0A
    float m_fRemainingDelayTime;                                                       // 0x0C
    float m_fSoundPlayVolume;                                                          // 0x10
    float m_fSoundPlayPitch;                                                           // 0x14
    unsigned int m_uCurrentItem;                                                       // 0x18
    Asura_Sound_PlayParams m_xPlayParams;                                              // 0x1C
    Asura_Sound_PlayParams m_xInitialPlayParams;                                       // 0x38
    Asura_Sound_VariablePlayParams *m_pxVariablePlayParams;                            // 0x54
    int m_iSoundSystemHandle;                                                          // 0x58
    Asura_Sound_Event_Controller *m_apxNextController[4];                             // 0x5C
};
typedef char AsuraSoundEventControllerSize[sizeof(Asura_Sound_Event_Controller) == 0x6c ? 1 : -1];

#endif
