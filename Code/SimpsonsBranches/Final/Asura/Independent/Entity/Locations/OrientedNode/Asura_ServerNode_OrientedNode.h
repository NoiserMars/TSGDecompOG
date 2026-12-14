#ifndef ASURA_SERVERNODE_ORIENTEDNODE_H
#define ASURA_SERVERNODE_ORIENTEDNODE_H

#include "Asura_ServerEntity_Node.h"
#include "Asura_StreamValueViews.h"   // Asura_Euler_3
// Server node plus an orientation.
class Asura_ServerNode_OrientedNode : public Asura_ServerEntity_Node {
public:
    Asura_ServerNode_OrientedNode(unsigned int uGuid);
    virtual ~Asura_ServerNode_OrientedNode() {}
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsBaseOrDerivativeOf(unsigned short usClassification) const;
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);

    Asura_Euler_3 m_xOrientation;   // 0x28
};
typedef char AsuraServerNodeOrientedNodeSize[sizeof(Asura_ServerNode_OrientedNode) == 52 ? 1 : -1];

#endif
