#ifndef ASURA_SERVERENTITY_ACTIVATABLEWITHPOSITION_H
#define ASURA_SERVERENTITY_ACTIVATABLEWITHPOSITION_H
#include "Asura_ServerEntity_Activatable.h"
#include "Asura_HashedList.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"

// Activatable server entity with a position and orientation, saved with it. All of them sit in one hashed list.
class Asura_ServerEntity_ActivatableWithPosition : public Asura_ServerEntity_Activatable {
public:
    Asura_ServerEntity_ActivatableWithPosition(unsigned int uGuid);
    virtual ~Asura_ServerEntity_ActivatableWithPosition();
    Asura_ServerEntity_ActivatableWithPosition(unsigned int uGuid, const char *&pcChunkBuffer);
protected:
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
public:
    const Asura_Vector_3 &GetPosition() const { return m_xPosition; }

protected:
    Asura_Vector_3 m_xPosition;                 // 0x18
    Asura_Matrix_3x3 m_xOrientation;            // 0x24
private:
    static Asura_Hashed_List<Asura_ServerEntity_ActivatableWithPosition> s_xList;
};
typedef char AsuraServerActivatableWithPositionSize[sizeof(Asura_ServerEntity_ActivatableWithPosition) == 72 ? 1 : -1];

#endif
