#ifndef ASURA_SERVERENTITY_NODE_H
#define ASURA_SERVERENTITY_NODE_H

#include "Asura_Entity_Server.h"
#include "Asura_Vector_3.h"
#include "Asura_HashedList.h"
// Route node base (AI actors move between these). Position, outgoing splines, active / occupied / valid flags.
// Nodes live in a list keyed by guid.
class Asura_ServerEntity_Node : public Asura_Entity_Server {
public:
    Asura_ServerEntity_Node(unsigned int uGuid);
    virtual ~Asura_ServerEntity_Node();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void OnActivation();
    virtual void OnDeactivation();
    virtual bool IsAvailable() const;
    virtual bool IsBaseOrDerivativeOf(unsigned short usClassification) const;
    // NOTE: declared after the new slots, matching the original order.
    virtual bool CanBeSavedToChunk() const;
    virtual bool IsFilledFromChunkBuffer() const;
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    // Finds a live node by guid; 999 finds nothing.
    static Asura_Hashed_List<Asura_ServerEntity_Node> s_xNodeList;
    static Asura_ServerEntity_Node *FindNode(unsigned int guid)
    {
        Asura_ServerEntity_Node *pxNode;
        Asura_Hashed_Node<Asura_ServerEntity_Node> *node;
        if (guid == 999) return 0;
        for (node = s_xNodeList.m_ppxHeadOfList[guid & (s_xNodeList.m_uHashSize - 1)]; node; node = node->m_pxNext) {
            pxNode = node->m_pxObject;
            if (guid == pxNode->GetGuid() && !pxNode->IsDestroyed() && !node->m_bDeleted)
                return pxNode;
        }
        return 0;
    }
    bool IsActive() const { return m_bIsActive; }
    unsigned int GetNumberOfSplines() const { return m_uNumberOfSplines; }

    union {
        unsigned int m_uNodeFlags;                              // 0x14
        struct {
            unsigned int m_bIsActive : 1;
            unsigned int m_bIsOccupied : 1;
            unsigned int m_usSplittingPlane : 2;
            unsigned int m_uNumberOfSplines : 8;
            unsigned int m_bIsSmoothOverNode : 1;
            unsigned int m_bIsValid : 1;
            unsigned int SpareBits_NodeFlags : 18;
        };
    };
    Asura_Vector_3 m_xPosition;                                 // 0x18
    unsigned int *m_puSplines;                                  // 0x24
};
typedef char AsuraServerEntityNodeSize[sizeof(Asura_ServerEntity_Node) == 40 ? 1 : -1];

#endif
