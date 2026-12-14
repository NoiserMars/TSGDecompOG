#ifndef SIMP_SERVERENTITY_SHOVER_H
#define SIMP_SERVERENTITY_SHOVER_H
// Shover. Pushes actors inside its box sideways and upwards while it's active.
#include "Axon_PickupViews.h"
#include "Asura_HashedList.h"

class Asura_Message;
class Asura_Chunk_Stream;

// Pushes the actors inside its bounding box with a lateral and vertical impulse at its angle while active.
// Every shover is kept in s_xList.
class Simp_ServerEntity_Shover : public Simp_ServerEntity_PhysicalObject {
public:
    Simp_ServerEntity_Shover(unsigned int uGUID);
    virtual ~Simp_ServerEntity_Shover();
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBfr);
    static void CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr);
    virtual void Update();
    virtual bool IsActive() const { return m_bIsActive; }
    virtual bool HandleMessage(const Asura_Message *pxMsg);

    inline void SetIsActive(bool bIsActive);

    union {
        unsigned int m_uShoverFlags;                                                  // 0x24
        struct {
            unsigned int m_bIsActive : 1;                                             // bit 31
            unsigned int m_bAddImpulse : 1;                                           // bit 30
            unsigned int m_bIgnoreFlungMoves : 1;                                     // when set, an actor's current flung move doesn't stop a knock-down
            unsigned int SpareBits_ShoverFlags : 29;
        };
    };
    Asura_Bounding_Box m_xBB;                                                         // 0x28 the push area
    float m_fLateral;                                                                 // 0x40 (10.0 at construction)
    float m_fVertical;                                                                // 0x44 (5.0)
    float m_fAngle;                                                                   // 0x48 (0.0)
    unsigned int m_uIgnoreGuid;                                                       // 0x4C an actor that is never pushed (999: none)

    static Asura_Hashed_List<Simp_ServerEntity_Shover> s_xList;
};
typedef char SimpServerShoverFlagsOffset[(unsigned)&((Simp_ServerEntity_Shover *)0)->m_uShoverFlags == 36 ? 1 : -1];
typedef char SimpServerShoverGuidOffset[(unsigned)&((Simp_ServerEntity_Shover *)0)->m_uIgnoreGuid == 76 ? 1 : -1];
typedef char SimpServerShoverSize[sizeof(Simp_ServerEntity_Shover) == 188 ? 1 : -1];

// The list is keyed on each entity's guid.
// NOTE: this list keeps its own add and remove bodies, reading the guid directly.
template <> inline void Asura_Hashed_List<Simp_ServerEntity_Shover>::AddToList(Simp_ServerEntity_Shover *object)
{
    unsigned int index = object->Guid & (m_uHashSize - 1);
    Asura_Hashed_Node<Simp_ServerEntity_Shover> *node = new Asura_Hashed_Node<Simp_ServerEntity_Shover>;
    node->m_pxObject = object;
    node->m_pxNext = m_ppxHeadOfList[index];
    node->m_bDeleted = false;
    m_ppxHeadOfList[index] = node;
}

template <> inline void Asura_Hashed_List<Simp_ServerEntity_Shover>::RemoveFromList(Simp_ServerEntity_Shover *object)
{
    unsigned int index = object->Guid & (m_uHashSize - 1);
    Asura_Hashed_Node<Simp_ServerEntity_Shover> *previous = 0;
    for (Asura_Hashed_Node<Simp_ServerEntity_Shover> *node = m_ppxHeadOfList[index]; node;
         previous = node, node = node->m_pxNext) {
        if (node->m_pxObject == object) {
            if (m_uNumIterationsInProgress) {
                node->m_bDeleted = true;
            } else {
                if (previous)
                    previous->m_pxNext = node->m_pxNext;
                else
                    m_ppxHeadOfList[index] = node->m_pxNext;
                delete node;
            }
            return;
        }
    }
}
#endif
