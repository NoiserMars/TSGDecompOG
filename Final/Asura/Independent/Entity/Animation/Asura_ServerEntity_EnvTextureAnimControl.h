#ifndef ASURA_SERVERENTITY_ENVTEXTUREANIMCONTROL_H
#define ASURA_SERVERENTITY_ENVTEXTUREANIMCONTROL_H

#include "Asura_Entity_Server.h"

// Env texture animation client message: animation, speed, sequence.
class Asura_Message_EnvironmentTextureAnimation {
public:
    unsigned int m_uAnimHash;                   // 0x0
    short m_sSpeed;                             // 0x4 speed * 100
    unsigned char m_ucSequence;                 // 0x6
};
typedef char AsuraMessageEnvironmentTextureAnimationSize[sizeof(Asura_Message_EnvironmentTextureAnimation) == 8 ? 1 : -1];

// Env texture animation control. Animation hash, sequence and speed, sent to the clients.
class Asura_ServerEntity_EnvTextureAnimControl : public Asura_Entity_Server {
public:
    Asura_ServerEntity_EnvTextureAnimControl(unsigned int uGuid);
    // Creates the control and fills it from the chunk buffer.
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *pcChunkBuffer)
    {
        (new Asura_ServerEntity_EnvTextureAnimControl(uGuid))->InitialiseFromChunkBuffer(pcChunkBuffer);
    }
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
protected:
    virtual void MakeClientUpdateMessage();

    unsigned int m_uAnimHash;                   // 0x14
    unsigned int m_uSequence;                   // 0x18
    float m_fSpeed;                             // 0x1C
};
typedef char AsuraServerEntityEnvTextureAnimControlSize[sizeof(Asura_ServerEntity_EnvTextureAnimControl) == 32 ? 1 : -1];

#endif
