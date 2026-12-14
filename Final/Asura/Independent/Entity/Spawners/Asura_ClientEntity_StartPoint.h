#ifndef ASURA_CLIENTENTITY_STARTPOINT_H
#define ASURA_CLIENTENTITY_STARTPOINT_H

// Client start point: a position and orientation in the level where a player can start.
#include "Asura_Entity_Renderable.h"
#include "Asura_HashedList.h"
#include "Asura_StreamValueViews.h"   // Asura_Vector_3, Asura_Matrix_3x3
#include "Asura_Maths.h"
#include "Asura_Entity_Classification.h"

class Asura_Chunk_Stream;

// Start point: position, orientation and an active flag. All start points live in a hashed list.
class Asura_ClientEntity_StartPoint : public Asura_Entity_Client {
public:
    inline Asura_ClientEntity_StartPoint(unsigned int uGuid);
protected:
    virtual ~Asura_ClientEntity_StartPoint();
public:
    static void Create(unsigned int uGuid, Asura_Chunk_Stream &xStream);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);

protected:
    Asura_Vector_3 m_xPosition;                 // 0x08
    Asura_Matrix_3x3 m_xOrientation;            // 0x14
public:
    union {
        unsigned int m_uStartPointFlags;        // 0x38
        struct {
            unsigned int m_bActive : 1;
            unsigned int UnusedBits : 31;
        };
    };
private:
    static Asura_Hashed_List<Asura_ClientEntity_StartPoint> s_xList;
};
typedef char AsuraClientEntityStartPointSize[sizeof(Asura_ClientEntity_StartPoint) == 76 ? 1 : -1];

// Zero pos, identity orientation, start-point classification, active, added to the list.
inline Asura_ClientEntity_StartPoint::Asura_ClientEntity_StartPoint(unsigned int uGuid)
    : Asura_Entity_Client(uGuid), m_xPosition(Asura_Maths::ZeroVector3), m_xOrientation(Asura_Maths::IdentityMatrix3x3),
      m_uStartPointFlags(0)
{
    Classification = AsuraEntityClass_StartPoint;
    m_bActive = true;
    s_xList.AddToList(this);
}

#endif
