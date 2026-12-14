#ifndef ASURA_SOUND_EVENT_STORAGE_H
#define ASURA_SOUND_EVENT_STORAGE_H

// Sound-event storage: every loaded sound event and sample, in hash trees.
#include "Asura_TemplateHashTree.h"
#include "Asura_Sound_Event.h"

class Asura_Sound_Sample;

// Event tree entry: the event a hash names, and whether it survives a reset.
class Asura_Sound_Event_Mapping {
public:
    Asura_Sound_Event_Mapping() { m_bPermanent = false; }
    Asura_Sound_Event *m_pxEvent;                                                    // 0x00
    bool m_bPermanent;                                                               // 0x04
};
typedef char AsuraSoundEventMappingSize[sizeof(Asura_Sound_Event_Mapping) == 8 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Sound events and samples in hash trees keyed by hash. Items present at the reset point are flagged
//          permanent; the rest are deleted on reset.
//-----------------------------------------------------------------------------
class Asura_Sound_Event_Handler {
public:
    void Reset();
    void Shutdown();
    void SetResetPoint();
private:
    // Hash-tree traversal callbacks.
    static void DeleteEvent(unsigned int uHash, Asura_Sound_Event_Mapping *pxEventMapping);
    static void DeleteSample(unsigned int uHash, Asura_Sound_Sample **ppxSample);
    static void DeleteNonPermanentEvent(unsigned int uHash, Asura_Sound_Event_Mapping *pxEventMapping);
    static void DeleteNonPermanentSample(unsigned int uHash, Asura_Sound_Sample **ppxSample);
    static void FlagEventAsPermanent(unsigned int uHash, Asura_Sound_Event_Mapping *pxEventMapping);
    static void FlagSampleAsPermanent(unsigned int uHash, Asura_Sound_Sample **ppxSample);
public:
    Asura_Sound_Event *FindEvent(unsigned int uHash);
    void AddEventToTree(Asura_Sound_Event &xEvent);
    void AddEventMappingToTree(unsigned int uHash, unsigned int uNewHashID);
    Asura_Sound_Sample *FindSample(unsigned int uHash);
    void AddSampleToTree(Asura_Sound_Sample &xSample);
    void RemoveSampleFromTree(const Asura_Sound_Sample &xSample);
private:
    Asura_TemplateHashTree<Asura_Sound_Event_Mapping> m_xEventTree;                  // 0x00
    Asura_TemplateHashTree<Asura_Sound_Sample *> m_xSampleTree;                     // 0x18
};
typedef char AsuraSoundEventHandlerSize[sizeof(Asura_Sound_Event_Handler) == 0x30 ? 1 : -1];

// The one sound-event handler, with shutdown and reset.
class Asura_Sound_Event_Storage {
public:
    static void Shutdown();
    static void Reset();
    static Asura_Sound_Event_Handler s_xHandler;
};

#endif
