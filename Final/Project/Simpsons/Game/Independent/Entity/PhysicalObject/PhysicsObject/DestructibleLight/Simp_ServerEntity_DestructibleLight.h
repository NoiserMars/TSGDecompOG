#ifndef SIMP_SERVERENTITY_DESTRUCTIBLELIGHT_H
#define SIMP_SERVERENTITY_DESTRUCTIBLELIGHT_H
#include "Axon_PickupViews.h"
#include "Asura_ServerEntity_DestructibleLight.h"

// Server-side destructible light: the game's physics object combined with the engine's destructible light.
// No members of its own.
class Simp_ServerEntity_DestructibleLight : public Simp_ServerEntity_PhysicsObject, public virtual Asura_ServerEntity_DestructibleLight {
public:
    Simp_ServerEntity_DestructibleLight(unsigned int uGuid);
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    // Both bases override these, so the final overriders go here.
    virtual bool HandleMessage(const Asura_Message *pxMsg);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void Update();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsFilledFromChunkBuffer() const;
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&);
    virtual void MakeClientUpdateMessage();
};

#endif
