#ifndef ASURA_SERVERENTITY_FMVTRIGGER_H
#define ASURA_SERVERENTITY_FMVTRIGGER_H

#include "Asura_ServerEntity_Trigger.h"
#include "Asura_StringView.h"

// Plays an FMV when triggered. Holds the video name and the platforms it plays on; the Wii needs its Wii flag set.
class Asura_ServerEntity_FMVTrigger : public Asura_ServerEntity_Trigger {
public:
    Asura_ServerEntity_FMVTrigger(unsigned int uGuid, const char *&pcChunkBuffer);
protected:
    virtual bool IsTriggered() { return false; }
    virtual void OnTrigger();
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
private:
    void PlatformProject_PlayFMV() const;

protected:
    Asura_String m_xFMVName;                                                         // 0x20
    union {
        unsigned int m_uFlags;                                                       // 0x2C
        struct {
            unsigned int m_bPC : 1;
            unsigned int m_bPS2 : 1;
            unsigned int m_bXBox : 1;
            unsigned int m_bGC : 1;
            unsigned int m_bPSP : 1;
            unsigned int m_bPS3 : 1;
            unsigned int m_bXBox360 : 1;
            unsigned int m_bWii : 1;
        };
    };
};

typedef char AsuraServerFMVTriggerSize[sizeof(Asura_ServerEntity_FMVTrigger) == 48 ? 1 : -1];

#endif
