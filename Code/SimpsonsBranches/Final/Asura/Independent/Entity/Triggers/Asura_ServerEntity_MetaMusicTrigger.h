#ifndef ASURA_SERVERENTITY_METAMUSICTRIGGER_H
#define ASURA_SERVERENTITY_METAMUSICTRIGGER_H

#include "Asura_ServerEntity_Activatable.h"

// Interactive music trigger. Picks a track; can play / restart it, raise its priority, or switch the music to
// ambient, tension or action.
class Asura_ServerEntity_MetaMusicTrigger : public Asura_ServerEntity_Activatable {
public:
    // Trigger flags: priority, play / restart the track, state to change to.
    enum {
        ASURA_METAMUSICTRIGGER_FLAG_HIGH_PRIORITY = 0x01,
        ASURA_METAMUSICTRIGGER_FLAG_AMBIENT = 0x02,
        ASURA_METAMUSICTRIGGER_FLAG_TENSION = 0x04,
        ASURA_METAMUSICTRIGGER_FLAG_ACTION = 0x08,
        ASURA_METAMUSICTRIGGER_FLAG_PLAY = 0x10,
        ASURA_METAMUSICTRIGGER_FLAG_RESTART = 0x20
    };
    Asura_ServerEntity_MetaMusicTrigger(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Asura_ServerEntity_MetaMusicTrigger() {}
protected:
    virtual void OnTrigger();
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);

    unsigned int m_uTrackID;                                                         // 0x18
    unsigned int m_uFlags;                                                           // 0x1C 0x01 high priority, 0x10 play, 0x20 restart, 0x02 / 0x04 / 0x08 ambient / tension / action
};
typedef char AsuraServerMetaMusicTriggerSize[sizeof(Asura_ServerEntity_MetaMusicTrigger) == 32 ? 1 : -1];

#endif
