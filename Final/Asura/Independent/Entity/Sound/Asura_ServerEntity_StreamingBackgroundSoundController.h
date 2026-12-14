#ifndef ASURA_SERVERENTITY_STREAMINGBACKGROUNDSOUNDCONTROLLER_H
#define ASURA_SERVERENTITY_STREAMINGBACKGROUNDSOUNDCONTROLLER_H

#include "Asura_Entity_Server.h"
#include "Asura_Entity_Classification.h"

// Streaming background sound switch. On a message, passes its sound ID to the streaming background sound system,
// which acts on that sound. Never updates, no client updates.
class Asura_ServerEntity_StreamingBackgroundSoundController : public Asura_Entity_Server {
public:
    Asura_ServerEntity_StreamingBackgroundSoundController(unsigned int uGuid)
        : Asura_Entity_Server(uGuid), m_uSoundID(0)
    {
        Classification = AsuraEntityClass_StreamingBackgroundSoundController;
        SetNeverUpdateClient();
        SetNeverUpdates(true);
    }
    virtual ~Asura_ServerEntity_StreamingBackgroundSoundController();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    static void Create(unsigned int uGuid, Asura_Chunk_Stream &xStream);

private:
    unsigned int m_uSoundID;                    // 0x14 streaming background sound it switches
};
typedef char AsuraStreamingBackgroundSoundControllerSize[sizeof(Asura_ServerEntity_StreamingBackgroundSoundController) == 24 ? 1 : -1];

#endif
