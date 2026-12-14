#ifndef SIMP_SERVERENTITY_ADVANCEDLIGHT_H
#define SIMP_SERVERENTITY_ADVANCEDLIGHT_H
#include "Simp_ServerEntity_DestructibleLight.h"
#include "Asura_ServerEntity_AdvancedLight.h"

// Server-side destructible advanced light: the game's destructible light + the engine's advanced light. No
// members of its own.
class Simp_ServerEntity_AdvancedLight : public Simp_ServerEntity_DestructibleLight, public virtual Asura_ServerEntity_AdvancedLight {
public:
    Simp_ServerEntity_AdvancedLight(unsigned int uGuid);
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void MakeDead();
    virtual void Update();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsFilledFromChunkBuffer() const;
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&);
    virtual void MakeClientUpdateMessage();
};
typedef char SimpServerAdvancedLightSize[sizeof(Simp_ServerEntity_AdvancedLight) == 440 ? 1 : -1];

#endif
