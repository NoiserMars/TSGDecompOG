#ifndef ASURA_SERVERENTITY_CUTSCENECONTROLLER_H
#define ASURA_SERVERENTITY_CUTSCENECONTROLLER_H

#include "Asura_Attractor_EntityViews.h"   // Asura_Entity_Server
#include "Asura_StringView.h"
class Asura_Message;
class Asura_Chunk_Stream;

// Cutscene, server half. Name, state flags (disabled, playing, messages only, ...), enabled events, timer. The front
// end reads the playing flag.
class Asura_ServerEntity_CutsceneController : public Asura_Entity_Server {
public:
    Asura_ServerEntity_CutsceneController(unsigned int guid, const char *&chunkBuffer);
    virtual ~Asura_ServerEntity_CutsceneController();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void MakeClientUpdateMessage();
    void UpdatePlayingFlag();
private:
    void Activate(bool bCutsceneStartsActive, float fTimer);
public:

    Asura_String CutsceneName;                  // 0x14
    union {
        unsigned int m_uStateFlags;             // 0x20
        struct {
            unsigned int m_uCheckStartActiveFlag : 1;
            unsigned int m_uDisabled : 1;
            unsigned int m_uManuallyDisabled : 1;
            unsigned int m_uPlaying : 1;
            unsigned int m_uCheckForCutsceneRestartAfterLoad : 1;
            unsigned int m_uTriggerMessagesOnly : 1;
            unsigned int m_uSkipMessagesAfterLoad : 1;
            unsigned int m_uUnusedStateFlags : 25;
        };
    };
    unsigned int m_uEnabledEvents;              // 0x24
    float m_fTimer;                             // 0x28
};
typedef char CutsceneControllerFlags[(unsigned int)&((Asura_ServerEntity_CutsceneController *)0)->m_uStateFlags == 32 ? 1 : -1];
typedef char CutsceneControllerSize[sizeof(Asura_ServerEntity_CutsceneController) == 0x2c ? 1 : -1];

#endif
