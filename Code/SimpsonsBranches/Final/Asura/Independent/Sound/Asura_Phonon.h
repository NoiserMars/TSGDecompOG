#ifndef ASURA_PHONON_H
#define ASURA_PHONON_H

#include "Asura_StreamValueViews.h"   // Asura_Vector_3, Asura_Quat, Asura_Bounding_Box
#include "Asura_OrientedVolume.h"
#include "Asura_TemplateHashTree.h"
#include "Asura_Phonon_System.h"
#include "Asura_Guid.h"

class Asura_Sound_Event;

// Phonon (placed sound source). Sound event, position, spherical or cuboid falloff radii, bounding box,
// orientation, retrigger settings, active state.
class Asura_Phonon {
    friend class Asura_Phonon_Handler;
public:
    // No GUID yet, no sound event.
    Asura_Phonon()
    {
        m_pxEvent = 0;
        m_uGuid = ASURA_GUID_UNREGISTERED;
    }
    void CalculateLargestRadius();
    void Activate();
    void Deactivate();
    void Trigger();
    void SetPosition(const Asura_Vector_3 &xPosition);
    Asura_Vector_3 GetPosition() const { return m_xPosition; }
    float GetInnerRadius() const { return m_fInnerRadius; }
    float GetOuterRadius() const { return m_fOuterRadius; }
    bool GetUseCuboidFalloff() const { return m_bUseCuboidFalloff; }
    const Asura_Vector_3 &GetInnerCuboidRadius() const { return m_xInnerCuboidRadius; }
    const Asura_Vector_3 &GetOuterCuboidRadius() const { return m_xOuterCuboidRadius; }
    bool GetUseOrient() const { return m_bUseOrient; }
    const Asura_Quat &GetOrient() const { return m_xOrient; }

private:
    unsigned int m_uGuid;                               // 0x0
public:
    Asura_Sound_Event *m_pxEvent;                       // 0x4
    Asura_Vector_3 m_xPosition;                         // 0x8
    float m_fInnerRadius;                               // 0x14
    float m_fOuterRadius;                               // 0x18
    Asura_Vector_3 m_xInnerCuboidRadius;                // 0x1C
    Asura_Vector_3 m_xOuterCuboidRadius;                // 0x28
private:
    float m_fLargestRadius;                             // 0x34
public:
    Asura_OrientedVolume m_xBoundingBox;                // 0x38 orientation is read from version 1 chunks
    Asura_Quat m_xOrient;                               // 0x60
    bool m_bUseCuboidFalloff;                           // 0x70
    bool m_bStartsActive;                               // 0x71
    bool m_bUseBoundingBox;                             // 0x72
    bool m_bInvertBoundingBox;                          // 0x73
    bool m_bUseOrient;                                  // 0x74
    bool m_bRetriggerable;                              // 0x75
    bool m_bUseRetriggerRadius;                         // 0x76
    bool m_bUseRetriggerBoundingBox;                    // 0x77
    float m_fRetriggerRadius;                           // 0x78
    Asura_Bounding_Box m_xRetriggerBoundingBox;         // 0x7C
private:
    int m_iSoundEventHandle;                            // 0x94
    bool m_bShouldTrigger;                              // 0x98
public:
    bool m_bHasChanged;                                 // 0x99
    bool m_bIsActive;                                   // 0x9A
};
typedef char AsuraPhononSize[sizeof(Asura_Phonon) == 156 ? 1 : -1];

// Every phonon, in a hash tree by GUID.
class Asura_Phonon_Handler {
public:
    void Reset() { m_xPhononTree.Reset(); }
    void Silence() { m_xPhononTree.Traverse(SilencePhonon); }
    void Update() { m_xPhononTree.Traverse(UpdatePhonon); }
    void Traverse(void (*pfnFunc)(unsigned int, Asura_Phonon *)) { m_xPhononTree.Traverse(pfnFunc); }
    // Stops every phonon's sound event first.
    ~Asura_Phonon_Handler() { Silence(); }
    Asura_Phonon *AllocatePhonon(unsigned int uGuid);
    Asura_Phonon *GetPhonon(unsigned int uGuid) { return m_xPhononTree.GetDataByHash(uGuid, true); }
private:
    static void SilencePhonon(unsigned int uHash, Asura_Phonon *pxPhonon);
    static void UpdatePhonon(unsigned int uHash, Asura_Phonon *pxPhonon);
    Asura_TemplateHashTree<Asura_Phonon> m_xPhononTree;   // 0x0
};
typedef char AsuraPhononHandlerSize[sizeof(Asura_Phonon_Handler) == 24 ? 1 : -1];

// Defined here, where the handler is complete.
inline Asura_Phonon *Asura_Phonon_System::GetPhonon(unsigned int uGuid) { return s_xHandler.GetPhonon(uGuid); }

inline void Asura_Phonon_System::Update()
{
    s_uNumPlayingPhonons = 0;
    s_xHandler.Update();
}

#endif
