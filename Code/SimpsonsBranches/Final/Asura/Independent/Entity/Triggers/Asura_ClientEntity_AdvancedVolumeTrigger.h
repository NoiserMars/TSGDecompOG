#ifndef ASURA_CLIENTENTITY_ADVANCEDVOLUMETRIGGER_H
#define ASURA_CLIENTENTITY_ADVANCEDVOLUMETRIGGER_H

// Client advanced volume trigger (one or more oriented volumes).
#include "Asura_ClientEntity_Trigger.h"

class Asura_OrientedVolume;
class Asura_Vector_3;

// Client trigger of one or more oriented volumes. List flags, optional specific entity GUID, trigger-once and
// trigger-on-not-occupied flags.
class Asura_ClientEntity_AdvancedVolumeTrigger : public Asura_ClientEntity_Trigger {
public:
    Asura_ClientEntity_AdvancedVolumeTrigger(unsigned int uGuid, const char *&pcChunkBuffer);
    Asura_ClientEntity_AdvancedVolumeTrigger(unsigned int uGuid);
    virtual ~Asura_ClientEntity_AdvancedVolumeTrigger();
protected:
    virtual void OnUnTrigger();
    virtual bool IsTriggered();
    virtual bool IsUnTriggered();
    virtual bool IsVolumeOccupied() { return false; }
public:
    bool Contains(const Asura_Vector_3 &xPosition);

protected:
    int m_iListFlags;                                                                // 0x14
    unsigned int m_uSpecificGuid;                                                    // 0x18
    int m_iNumberOfVolumes;                                                          // 0x1C
    Asura_OrientedVolume *m_pxVolumes;                                               // 0x20
public:
    union {
        struct {
            unsigned int m_bHasAlreadyTriggered : 1;
            unsigned int m_bTriggerOnce : 1;
            unsigned int m_bTriggerOnNotOccupied : 1;
            unsigned int SpareBits : 29;
        };
        unsigned int m_uFlags;                                                       // 0x24
    };
};

typedef char AsuraClientAdvancedVolumeTriggerFlags[(unsigned int)&((Asura_ClientEntity_AdvancedVolumeTrigger *)0)->m_uFlags == 36 ? 1 : -1];

#endif
