#ifndef ASURA_SERVERENTITY_MUSICTRIGGER_H
#define ASURA_SERVERENTITY_MUSICTRIGGER_H

#include "Asura_ServerEntity_Activatable.h"

// Starts a music track; fade-in time, volume, optional loop.
class Asura_ServerEntity_MusicTrigger : public Asura_ServerEntity_Activatable {
public:
    // The music flags.
    enum {
        ASURA_MUSICTRIGGER_FLAG_LOOPING = 0x01
    };
    virtual ~Asura_ServerEntity_MusicTrigger() {}
    Asura_ServerEntity_MusicTrigger(unsigned int uGuid, const char *&pcChunkBuffer);
    // NOTE: ctor never used by the game. Defined only so the file's float constants come out in the original order.
    Asura_ServerEntity_MusicTrigger();
protected:
    virtual void OnTrigger();
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);

    int m_iMusicTrack;                                                               // 0x18
    float m_fFadeTime;                                                               // 0x1C
    unsigned int m_uFlags;                                                           // 0x20 bit 0: looping
    float m_fVolume;                                                                 // 0x24
};
typedef char AsuraServerMusicTriggerSize[sizeof(Asura_ServerEntity_MusicTrigger) == 40 ? 1 : -1];

#endif
