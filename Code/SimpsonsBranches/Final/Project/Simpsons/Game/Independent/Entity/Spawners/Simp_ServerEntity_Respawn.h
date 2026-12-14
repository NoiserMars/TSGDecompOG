#ifndef SIMP_SERVERENTITY_RESPAWN_H
#define SIMP_SERVERENTITY_RESPAWN_H
// Respawn point. A start point where a player comes back after dying, unless something's standing on it.
#include "Simp_ServerEntity_StartPoint.h"
#include "Asura_HashedList.h"

// Adds no storage to the start point. IsRespawnPointBlocked says whether an object is in the way.
// Every respawn point is kept in s_xList.
class Simp_ServerEntity_Respawn : public Asura_ServerEntity_StartPoint {
public:
    inline Simp_ServerEntity_Respawn(unsigned int uGUID);
    virtual ~Simp_ServerEntity_Respawn();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsFilledFromChunkBuffer() const;
    virtual void FillInChunkBuffer(char *&);
    virtual int GetChunkBufferSize();
    virtual bool IsRespawnPointBlocked();
    static Asura_Hashed_List<Simp_ServerEntity_Respawn> s_xList;
    // The respawn point with this guid, or 0.
    static Simp_ServerEntity_Respawn *FindEntity(unsigned int guid) { return FindAttractorParent(s_xList, guid); }
};
typedef char SimpRespawnSize[sizeof(Simp_ServerEntity_Respawn) == 72 ? 1 : -1];

#endif
