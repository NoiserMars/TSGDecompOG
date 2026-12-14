#ifndef ASURA_SERVERENTITY_STARTPOINT_H
#define ASURA_SERVERENTITY_STARTPOINT_H

#include "Asura_Attractor_EntityViews.h"   // Asura_Entity_Server
#include "Asura_HashedList.h"

// Player start point: pos + orientation, can be made active / inactive. Kept in a list keyed by guid.
class Asura_ServerEntity_StartPoint : public Asura_Entity_Server {
public:
    Asura_ServerEntity_StartPoint(unsigned int uGuid);
protected:
    virtual ~Asura_ServerEntity_StartPoint();
public:
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
protected:
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
public:
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual bool CanBeSavedToChunk() const { return true; }
private:
    static Asura_Hashed_List<Asura_ServerEntity_StartPoint> s_xList;
protected:
    Asura_Vector_3 m_xPosition;                           // 0x14
    Asura_Matrix_3x3 m_xOrientation;                      // 0x20
public:
    union {
        unsigned int m_uStartPointFlags;                  // 0x44
        struct { unsigned int m_bActive:1; unsigned int UnusedBits:31; };
    };
    const Asura_Vector_3 &GetPosition() const { return m_xPosition; }
    Asura_Vector_3 &GetPosition() { return m_xPosition; }
    const Asura_Matrix_3x3 &GetOrientation() const { return m_xOrientation; }
    Asura_Matrix_3x3 &GetOrientation() { return m_xOrientation; }
};
typedef char AsuraStartPointFlagsOffset[(unsigned)&((Asura_ServerEntity_StartPoint *)0)->m_uStartPointFlags == 68 ? 1 : -1];

#endif
