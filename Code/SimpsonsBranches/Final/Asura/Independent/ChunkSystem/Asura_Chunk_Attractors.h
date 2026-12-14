#ifndef ASURA_CHUNK_ATTRACTORS_H
#define ASURA_CHUNK_ATTRACTORS_H

// Attractor chunks + the attractor data they load. An attractor is a capsule-shaped region of the level (fixed or
// entity-relative); the level's attractors live in a bounding-box tree and a hashed list.
#include "Asura_Chunk_Stream.h"

// Header at the start of every chunk; the ID also reads as four characters.
class Asura_Chunk_Header {
public:
    union { int ID; char TextID[4]; }; // 0x00
    int Size;                          // 0x04
    int Version;                       // 0x08
    int Flags;                         // 0x0C
};

// In-game (saved state) attractor chunk.
class Asura_Chunk_Attractors_InGame : public Asura_Chunk_Header {
public:
    bool Process(Asura_Chunk_Stream &stream) const;
    bool Process(const char *buffer) const;
    static void Create(Asura_Chunk_Stream &xStream);
    static void Create(Asura_ProtoSaveBlock *saveBlock);
};

// Level attractor chunk.
class Asura_Chunk_Attractors : public Asura_Chunk_Header {
public:
    bool Process(int xFileHandle) const;
};

// Common attractor data: radius, type, ID, flags, links to other attractors.
class Asura_Attractor_Data {
public:
    Asura_Attractor_Data();
    virtual ~Asura_Attractor_Data();
    float m_fRadius;                                    // 0x04
    unsigned int m_xType, m_uID, m_uFlags, m_uNumLinks; // 0x08, 0x0C, 0x10, 0x14
    unsigned int *m_puLinks;                            // 0x18
    unsigned int GetHash() const { return m_uID; }
    unsigned int GetGuid() const { return m_uID; }
};
// Attractor end point.
class Asura_Attractor_Node_Data {
public:
    Asura_Attractor_Node_Data();
    ~Asura_Attractor_Node_Data();
    Asura_Vector_3 m_xPosition; // 0x00
    void SetPosition(Asura_Vector_3 position) { m_xPosition = position; }
};
// Fixed attractor: capsule between two end points, with a normal. Point-inside test, and where a point lies
// relative to its axis.
class Asura_Attractor_Compiled : public Asura_Attractor_Data {
public:
    virtual ~Asura_Attractor_Compiled();
    virtual void GetNormal(Asura_Vector_3 &normal) const;
    Asura_Attractor_Node_Data m_axNodes[2]; // 0x1C
    Asura_Vector_3 m_xNormal;               // 0x34
    bool Contains(const Asura_Vector_3 &xPos, float fEndAdjustment, float fRadiusOverride) const;
    void GetRelativePosition(const Asura_Vector_3 &xPos, float fEndAdjustment,
        float *pfDistanceAlongAxis, Asura_Vector_3 *pxClosestPointOnAxis, float *pfDistanceFromAxis,
        Asura_Vector_3 *pxVectorFromAxis, bool bClampClosestPosToEnds) const;
    float GetAxisLength() const;
    void GetAxisDirection(Asura_Vector_3 &xDirection) const;
    bool CouldIntersect(const Asura_Bounding_Box &box) const;
};
// Attractor with end points relative to a parent entity; UpdatePosition moves it with the parent.
class Asura_Attractor_EntityRelative : public Asura_Attractor_Compiled {
public:
    Asura_Attractor_EntityRelative();
    virtual void GetNormal(Asura_Vector_3 &xNormal) const;
    virtual ~Asura_Attractor_EntityRelative();
    bool UpdatePosition();
    unsigned int m_uParentGuid;             // 0x40
    Asura_Vector_3 m_axRelativePosition[2]; // 0x44
private:
    unsigned int m_uFrameStamp; // 0x5C
    bool m_bPositionValid;      // 0x60
};

#include "Asura_LBAABB_Tree.h"
#include "Asura_HashedList.h"
//-----------------------------------------------------------------------------
// Purpose: Holds the level's attractors.
//-----------------------------------------------------------------------------
// Fixed and relative attractor arrays, the bounding-box tree for collecting attractors in a box, the hashed list,
// the shared link array.
class Asura_Attractor_Handler {
public:
    Asura_Attractor_Handler();
    ~Asura_Attractor_Handler();
    void Reset();
private:
    static Asura_Attractor_Handler *s_pxHandlerForCallback;
public:
    void CollectAttractors(const Asura_Bounding_Box &xBB,
        void (*callback)(void *, const Asura_Attractor_Compiled *), void *data);
private:
    static void CollectAttractorsBBCallback(unsigned int index);
    void (*m_pfnCallback)(void *, const Asura_Attractor_Compiled *); // 0x00
    void *m_pCallbackData;                                           // 0x04
public:
    int m_iNumCompiledAttractors;                           // 0x08
    Asura_Attractor_Compiled *m_pxCompiledAttractors;       // 0x0C
    int m_iNumRelativeAttractors;                           // 0x10
    Asura_Attractor_EntityRelative *m_pxRelativeAttractors; // 0x14
    void AllocateRelativeAttractors()
    {
        if (!m_iNumRelativeAttractors) m_pxRelativeAttractors = 0;
        else m_pxRelativeAttractors = new Asura_Attractor_EntityRelative[m_iNumRelativeAttractors];
    }
    Asura_LBAABB_Tree m_xAttractorTree; // 0x18
    Asura_Hashed_List<Asura_Attractor_Compiled> m_xAttractorList;
    unsigned int m_uNumLinks;
    unsigned int *m_puLinks;
};
class Asura_Message;
// Attractor service. One instance; owns the handler and answers attractor messages.
class Asura_Attractor_System {
public:
    static Asura_Attractor_System *Initialise();
    static void Shutdown();
    static void Reset();
    void CollectAttractors(const Asura_Bounding_Box &xBB,
        void (*callback)(void *, const Asura_Attractor_Compiled *), void *data);
    void HandleMessage(const Asura_Message *message);
    Asura_Attractor_Handler m_xHandler;
    static Asura_Attractor_System *s_pxInstance;
};

// Layout checks
typedef char ChunkHeaderSize[sizeof(Asura_Chunk_Header) == 16 ? 1 : -1];
typedef char AttractorDataSize[sizeof(Asura_Attractor_Data) == 28 ? 1 : -1];
typedef char AttractorCompiledSize[sizeof(Asura_Attractor_Compiled) == 64 ? 1 : -1];
typedef char AttractorRelativeSize[sizeof(Asura_Attractor_EntityRelative) == 100 ? 1 : -1];
typedef char AttractorHandlerSize[sizeof(Asura_Attractor_Handler) == 76 ? 1 : -1];
#endif
