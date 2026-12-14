#ifndef SIMP_SERVERENTITY_STARTPOINT_H
#define SIMP_SERVERENTITY_STARTPOINT_H

// Game-side start point: the engine start point plus which player starts there, as which character and
// blueprint.
#include "Asura_ServerEntity_StartPoint.h"
#include "Asura_HashedList.h"

// Player start point. Every start point is kept in s_xList.
class Simp_ServerEntity_StartPoint : public Asura_ServerEntity_StartPoint {
public:
    inline Simp_ServerEntity_StartPoint(unsigned int uGUID);
    virtual ~Simp_ServerEntity_StartPoint();
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsFilledFromChunkBuffer() const;
    virtual void FillInChunkBuffer(char *&);
    virtual int GetChunkBufferSize();
    // Creates a player at every start point.
    static void CreatePlayers();
    static Asura_Hashed_List<Simp_ServerEntity_StartPoint> s_xList;
    unsigned short m_usPlayerIndex;                       // 0x48 which player starts here
    unsigned short m_usCharacterClassification;           // 0x4A the character's classification
    unsigned int m_uPlayerBlueprintHashID;                // 0x4C the player's blueprint
};
typedef char SimpStartPointBlueprintOffset[(unsigned)&((Simp_ServerEntity_StartPoint *)0)->m_uPlayerBlueprintHashID == 76 ? 1 : -1];
typedef char SimpStartPointSize[sizeof(Simp_ServerEntity_StartPoint) == 80 ? 1 : -1];

#endif
